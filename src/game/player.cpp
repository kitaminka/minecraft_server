#include "game/player.hpp"
#include "game/game_server.hpp"
#include "logger/logger.hpp"
#include "protocol/client_session.hpp"
#include "protocol/packets/play_packets.hpp"
#include "protocol/types.hpp"
#include "world/chunk.hpp"
#include "world/world.hpp"

#include <bitset>
#include <chrono>
#include <cstdint>
#include <iostream>

void Player::keep_alive() {
  auto now = std::chrono::steady_clock::now();

  if (!keep_alive_replied &&
      std::chrono::duration_cast<std::chrono::seconds>(now - last_keep_alive) > std::chrono::seconds(KEEP_ALIVE_SECONDS)) {
    session.close();
    return;
  }

  if (keep_alive_replied) {
    send_keep_alive(now);
  }
}

void Player::send_keep_alive(std::chrono::steady_clock::time_point now) {
  clientbound::KeepAlive keep_alive_packet;
  keep_alive_packet.keep_alive_id = to_timestamp(now);
  session.send_packet(keep_alive_packet);
  last_keep_alive = now;
  keep_alive_replied = false;
}

Player::Player(ClientSession& session, int32_t entity_id, std::string_view username, UUID uuid)
    : entity_id(entity_id), username(username), uuid(uuid), session(session) {}

void Player::spawn() {
  clientbound::JoinGame join_packet;
  join_packet.entity_id = entity_id;
  session.send_packet(join_packet);

  clientbound::PlayerAbilities abilities_packet;
  session.send_packet(abilities_packet);

  clientbound::PlayerPositionAndLook pos_packet;
  pos_packet.teleport_id = 1;
  pos_packet.y = 80;
  session.send_packet(pos_packet);

  world::EncodedChunk chunk = world::World::encode_chunk(world::World::get_chunk(0, 0));

  clientbound::ChunkData chunk_packet;
  chunk_packet.sections_mask = chunk.sections_mask;
  chunk_packet.data = chunk.data;
  session.send_packet(chunk_packet);
}

int32_t Player::get_entity_id() const { return entity_id; }
UUID Player::get_uuid() const { return uuid; }
std::string Player::get_username() const { return username; }

void Player::handle_packet(int packet_id, ByteReader& reader) {
  switch (packet_id) {
  case serverbound::KeepAlive::ID:
    handle_keep_alive(reader);
    break;
  case serverbound::PlayerPosition::ID:
    handle_player_position(reader);
    break;
  case serverbound::PlayerLook::ID:
    handle_player_look(reader);
    break;
  case serverbound::PlayerPositionAndLook::ID:
    handle_player_position_and_look(reader);
    break;
  }
}

void Player::handle_keep_alive(ByteReader& reader) {
  if (keep_alive_replied) {
    session.close();
    return;
  }

  auto packet = serverbound::KeepAlive::read(reader);
  if (to_timestamp(last_keep_alive) != packet.keep_alive_id) {
    session.close();
    return;
  }

  logger::debug("{} player successfully replied to keep alive", username);
  keep_alive_replied = true;
}

void Player::handle_player_position(ByteReader& reader) {
  auto packet = serverbound::PlayerPosition::read(reader);

  x = packet.x;
  y = packet.feet_y;
  z = packet.z;
}

void Player::handle_player_look(ByteReader& reader) {
  auto packet = serverbound::PlayerLook::read(reader);

  yaw = packet.yaw;
  pitch = packet.pitch;
}

void Player::handle_player_position_and_look(ByteReader& reader) {
  auto packet = serverbound::PlayerPositionAndLook::read(reader);

  x = packet.x;
  y = packet.feet_y;
  z = packet.z;
  yaw = packet.yaw;
  pitch = packet.pitch;
}

int64_t Player::to_timestamp(std::chrono::steady_clock::time_point time) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch()).count();
}
