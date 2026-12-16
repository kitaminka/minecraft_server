#pragma once

#include "protocol/byte_reader.hpp"
#include "protocol/client_session.hpp"
#include "protocol/types.hpp"

#include <chrono>
#include <cstdint>
#include <string>

class Player {
public:
  Player(ClientSession& session, int32_t entity_id, std::string_view username, UUID uuid);

  void spawn();

  void keep_alive();

  void handle_packet(int packet_id, ByteReader& reader);

  int32_t get_entity_id() const;
  UUID get_uuid() const;
  std::string get_username() const;

  template <typename ClientBoundPacket> void send_packet(const ClientBoundPacket& packet) { session.send_packet(packet); }

private:
  static constexpr int KEEP_ALIVE_SECONDS = 30;

  int32_t entity_id;
  std::string username;
  UUID uuid;

  double x{0};
  double y{0};
  double z{0};
  float yaw{0};
  float pitch{0};

  std::chrono::steady_clock::time_point last_keep_alive{std::chrono::steady_clock::now()};
  bool keep_alive_replied{true};

  ClientSession& session;

  void handle_keep_alive(ByteReader& reader);

  void handle_player_position(ByteReader& reader);
  void handle_player_look(ByteReader& reader);
  void handle_player_position_and_look(ByteReader& reader);

  int64_t to_timestamp(std::chrono::steady_clock::time_point time);

  void send_keep_alive(std::chrono::steady_clock::time_point now);
};
