#include "game/player.hpp"
#include "logger/logger.hpp"
#include "protocol/client_session.hpp"
#include "protocol/packets/play_packets.hpp"
#include "protocol/types.hpp"
#include "world/world.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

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
  join_packet.gamemode = Gamemode::Creative;
  session.send_packet(join_packet);

  clientbound::PlayerAbilities abilities_packet;
  abilities_packet.flags = 0x01 | 0x04 | 0x08; // Invulnerable, Allow Flying, Creative Mode
  session.send_packet(abilities_packet);

  clientbound::PlayerPositionAndLook loc_packet;
  loc_packet.teleport_id = 1;
  loc_packet.x = location.x;
  loc_packet.y = location.y;
  loc_packet.z = location.z;
  session.send_packet(loc_packet);
}

void Player::update_chunks(world::World& world, int view_distance) {
  world::ChunkPos center = to_chunk_pos(location.x, location.z);
  if (last_chunk_pos == center) {
    return;
  }
  last_chunk_pos = center;

  for (auto it = loaded_chunks.begin(); it != loaded_chunks.end();) {
    if (std::abs(it->x - center.x) > view_distance || std::abs(it->z - center.z) > view_distance) {
      clientbound::UnloadChunk unload_packet{.chunk_x = it->x, .chunk_z = it->z};
      session.send_packet(unload_packet);
      it = loaded_chunks.erase(it);
    } else {
      ++it;
    }
  }

  for (int32_t cx = center.x - view_distance; cx <= center.x + view_distance; cx++) {
    for (int32_t cz = center.z - view_distance; cz <= center.z + view_distance; cz++) {
      world::ChunkPos pos{cx, cz};
      if (loaded_chunks.contains(pos)) {
        continue;
      }

      if (const world::Chunk* chunk = world.get_loaded_chunk(pos)) {
        send_chunk(pos, *chunk);
      } else {
        world.request_chunk(pos);
      }
    }
  }
}

bool Player::needs_chunk(world::ChunkPos pos, int view_distance) const {
  if (!last_chunk_pos.has_value() || loaded_chunks.contains(pos)) {
    return false;
  }

  world::ChunkPos center = to_chunk_pos(location.x, location.z);
  return std::abs(pos.x - center.x) <= view_distance && std::abs(pos.z - center.z) <= view_distance;
}

void Player::send_chunk(world::ChunkPos pos, const world::Chunk& chunk) {
  world::EncodedChunk encoded = world::World::encode_chunk(chunk);
  clientbound::ChunkData chunk_packet{.chunk_x = pos.x,
                                      .chunk_z = pos.z,
                                      .all_sections = true,
                                      .sections_mask = encoded.sections_mask,
                                      .data = std::move(encoded.data),
                                      .block_entity_count = 0};
  session.send_packet(chunk_packet);
  loaded_chunks.insert(pos);
}

world::ChunkPos Player::to_chunk_pos(double x, double z) {
  return world::ChunkPos{static_cast<int32_t>(std::floor(x / 16.0)), static_cast<int32_t>(std::floor(z / 16.0))};
}

int32_t Player::get_entity_id() const { return entity_id; }
UUID Player::get_uuid() const { return uuid; }
std::string Player::get_username() const { return username; }
Player::Location Player::get_location() const { return location; }
uint16_t Player::get_held_block() const { return hotbar_blocks[held_slot]; }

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

  location.x = packet.x;
  location.y = packet.feet_y;
  location.z = packet.z;
}

void Player::handle_player_look(ByteReader& reader) {
  auto packet = serverbound::PlayerLook::read(reader);

  location.yaw = packet.yaw;
  location.pitch = packet.pitch;
}

void Player::handle_player_position_and_look(ByteReader& reader) {
  auto packet = serverbound::PlayerPositionAndLook::read(reader);

  location.x = packet.x;
  location.y = packet.feet_y;
  location.z = packet.z;
  location.yaw = packet.yaw;
  location.pitch = packet.pitch;
}

void Player::handle_held_item_change(ByteReader& reader) {
  auto packet = serverbound::HeldItemChange::read(reader);
  if (packet.slot >= 0 && packet.slot < static_cast<int16_t>(hotbar_blocks.size())) {
    held_slot = static_cast<uint8_t>(packet.slot);
  }
}

void Player::handle_creative_inventory_action(ByteReader& reader) {
  auto packet = serverbound::CreativeInventoryAction::read(reader);
  if (packet.slot < 36 || packet.slot > 44) {
    return;
  }

  std::size_t index = static_cast<std::size_t>(packet.slot - 36);
  if (packet.item_id > 0 && packet.item_id < 256) {
    hotbar_blocks[index] = static_cast<uint16_t>((packet.item_id << 4) | (packet.item_damage & 0xF));
  } else {
    hotbar_blocks[index] = 0;
  }
}

int64_t Player::to_timestamp(std::chrono::steady_clock::time_point time) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch()).count();
}
