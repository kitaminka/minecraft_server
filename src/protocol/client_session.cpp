#include "protocol/client_session.hpp"
#include "logger/logger.hpp"
#include "network/tcp_connection.hpp"
#include "protocol/byte_reader.hpp"
#include "protocol/packets/handshaking_packets.hpp"
#include "protocol/packets/login_packets.hpp"
#include "protocol/packets/status_packets.hpp"
#include "protocol/types.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <span>
#include <string>

ClientSession::ClientSession(TcpConnection& connection, Callbacks callbacks) : connection(connection), callbacks(std::move(callbacks)) {}

int ClientSession::on_data(std::span<const uint8_t> buffer) {
  ByteReader reader(buffer);
  int bytes_consumed = 0;

  while (reader.remaining() > 0) {
    VarInt raw_length = 0;
    try {
      raw_length = reader.read_varint();
    } catch (const std::exception& e) {
      // Not an error usually
      logger::debug("Failed to read packet length: {}", e.what());
      break;
    }

    if (raw_length <= 0) {
      logger::error("Client sent invalid packet length: {}", raw_length);
      close();
      break;
    }

    size_t packet_length = static_cast<size_t>(raw_length);
    if (reader.remaining() < packet_length) {
      logger::debug("Not full packet received");
      break;
    }

    int id_start = reader.get_pos();
    VarInt packet_id = 0;
    try {
      packet_id = reader.read_varint();
    } catch (const std::exception& e) {
      logger::error("Failed to read packet ID: {}", e.what());
      close();
      break;
    }
    logger::debug("Got packet with ID: {}", packet_id);
    size_t id_length = reader.get_pos() - id_start;

    if (id_length > packet_length) {
      logger::error("Received packet length smaller than packet ID");
      close();
      break;
    }

    size_t payload_size = packet_length - id_length;
    auto packet_data = buffer.subspan(reader.get_pos(), payload_size);
    ByteReader data_reader(packet_data);

    try {
      handle_packet_data(packet_id, data_reader);
    } catch (const std::exception& e) {
      logger::error("Failed to handle packet: {} {}", packet_id, e.what());
      close();
      break;
    }

    reader.skip(payload_size);
    bytes_consumed = reader.get_pos();
  }

  return bytes_consumed;
}

void ClientSession::handle_packet_data(int packet_id, ByteReader& reader) {
  switch (state) {
  case State::Handshaking:
    handshaking_handler(packet_id, reader);
    break;
  case State::Status:
    status_handler(packet_id, reader);
    break;
  case State::Login:
    login_handler(packet_id, reader);
    break;
  case State::Play:
    play_handler(packet_id, reader);
    break;
  }
}

void ClientSession::handshaking_handler(int packet_id, ByteReader& reader) {
  switch (packet_id) {
  case serverbound::Intention::ID:
    handle_intention(reader);
    break;
  }
}

void ClientSession::status_handler(int packet_id, ByteReader& reader) {
  switch (packet_id) {
  case serverbound::StatusRequest::ID:
    handle_status_request();
    break;
  case serverbound::PingRequest::ID:
    handle_ping_request(reader);
    break;
  }
}

void ClientSession::login_handler(int packet_id, ByteReader& reader) {
  switch (packet_id) {
  case serverbound::LoginStart::ID:
    handle_login_start(reader);
    break;
  }
}

void ClientSession::play_handler(int packet_id, ByteReader& reader) {
  callbacks.on_play_packet(connection.ufd.get_fd(), packet_id, reader);
}

void ClientSession::handle_intention(ByteReader& reader) {
  serverbound::Intention packet = serverbound::Intention::read(reader);
  logger::debug("Protocol version: {} Server address: {} Port: {}", packet.protocol_version, packet.server_address, packet.server_port);

  switch (packet.intent) {
  case serverbound::Intention::Intent::Status:
    state = State::Status;
    logger::debug("Setting state to Status");
    break;
  case serverbound::Intention::Intent::Login:
    state = State::Login;
    logger::debug("Setting state to Login");
    break;
  }
}

void ClientSession::handle_status_request() {
  std::string status = callbacks.on_status_request();

  clientbound::StatusResponse response_packet = {.json_status = status};

  send_packet(response_packet);
}

void ClientSession::handle_ping_request(ByteReader& reader) {
  serverbound::PingRequest packet = serverbound::PingRequest::read(reader);

  clientbound::PingResponse response_packet = {.timestamp = packet.timestamp};

  send_packet(response_packet);
  connection.close(true);
}

void ClientSession::handle_login_start(ByteReader& reader) {
  serverbound::LoginStart packet = serverbound::LoginStart::read(reader);

  if (callbacks.on_login_packet(*this, packet.username)) {
    state = State::Play;
    callbacks.on_play_start(get_fd());
  } else {
    close(true);
  }
}

void ClientSession::send_raw(std::span<uint8_t> outgoing) { connection.send(outgoing); }

int ClientSession::get_fd() { return connection.ufd.get_fd(); }

void ClientSession::close(bool after_writing) { connection.close(after_writing); }
