#pragma once

#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

enum class Dimension { Nether = -1, Overworld = 0, End = 1 };

enum class Difficulty { Peaceful, Easy, Normal, Hard };

namespace serverbound {
struct KeepAlive {
  static constexpr VarInt ID = 0x0B;

  int64_t keep_alive_id;

  static KeepAlive read(ByteReader& reader) { return {.keep_alive_id = reader.read_long()}; }
};

struct PlayerPosition {
  static constexpr VarInt ID = 0x0D;

  double x{0};
  double feet_y{0};
  double z{0};
  bool on_ground{true};

  static PlayerPosition read(ByteReader& reader) {
    return {.x = reader.read_double(),
            .feet_y = reader.read_double(),
            .z = reader.read_double(),
            .on_ground = reader.read_bool()};
  }
};

struct PlayerLook {
  static constexpr VarInt ID = 0x0F;

  float yaw{0};
  float pitch{0};
  bool on_ground{true};

  static PlayerLook read(ByteReader& reader) {
    return {.yaw = reader.read_float(),
            .pitch = reader.read_float(),
            .on_ground = reader.read_bool()};
  }
};

struct PlayerPositionAndLook {
  static constexpr VarInt ID = 0x0E;

  double x{0};
  double feet_y{0};
  double z{0};
  float yaw{0};
  float pitch{0};
  bool on_ground{true};

  static PlayerPositionAndLook read(ByteReader& reader) {
    return {.x = reader.read_double(),
            .feet_y = reader.read_double(),
            .z = reader.read_double(),
            .yaw = reader.read_float(),
            .pitch = reader.read_float(),
            .on_ground = reader.read_bool()};
  }
};
}

namespace clientbound {
struct JoinGame {
  static constexpr VarInt ID = 0x23;

  int32_t entity_id;
  uint8_t gamemode{0};
  Dimension dimension{Dimension::Overworld};
  Difficulty difficulty{Difficulty::Peaceful};
  uint8_t max_players{0};
  std::string level_type{"default"};
  bool reduced_debug_info{false};

  void write(ByteWriter& writer) const {
    writer.write_int(entity_id);
    writer.write_byte(gamemode);
    writer.write_int(static_cast<int32_t>(dimension));
    writer.write_byte(static_cast<uint8_t>(difficulty));
    writer.write_byte(max_players);
    writer.write_string(level_type);
    writer.write_bool(reduced_debug_info);
  }
};

struct PlayerAbilities {
  static constexpr VarInt ID = 0x2C;

  uint8_t flags{0};
  float flying_speed{0.05F};
  float view_modifier{0.1F};

  void write(ByteWriter& writer) const {
    writer.write_byte(flags);
    writer.write_float(flying_speed);
    writer.write_float(view_modifier);
  }
};

struct PlayerPositionAndLook {
  static constexpr VarInt ID = 0x2F;

  double x{0};
  double y{0};
  double z{0};
  float yaw{0};
  float pitch{0};
  uint8_t flags{0};
  VarInt teleport_id;

  void write(ByteWriter& writer) const {
    writer.write_double(x);
    writer.write_double(y);
    writer.write_double(z);
    writer.write_float(yaw);
    writer.write_float(pitch);
    writer.write_byte(flags);
    writer.write_varint(teleport_id);
  }
};

struct KeepAlive {
  static constexpr VarInt ID = 0x1F;

  int64_t keep_alive_id;

  void write(ByteWriter& writer) const { writer.write_long(keep_alive_id); }
};

struct ChunkData {
  static constexpr VarInt ID = 0x20;

  int32_t chunk_x{0};
  int32_t chunk_z{0};

  bool all_sections{true};

  VarInt sections_mask{0};

  std::vector<uint8_t> data;

  VarInt block_entity_count{0}; // Does not support block entities

  void write(ByteWriter& writer) const {
    writer.write_int(chunk_x);
    writer.write_int(chunk_z);
    writer.write_bool(all_sections);
    writer.write_varint(sections_mask);
    writer.write_varint(data.size());
    writer.write_bytes(data);
    writer.write_varint(block_entity_count);
  }
};

struct PlayerListItem {
  static constexpr VarInt ID = 0x2E;

  enum class Action : VarInt { AddPlayer, UpdateGamemode, UpdateLatency, UpdateDisplayName, RemovePlayer };

  Action action{PlayerListItem::Action::AddPlayer};

  std::vector<ListPlayer> players;

  void write(ByteWriter& writer) const {
    writer.write_varint(VarInt(action));
    writer.write_varint(players.size());
    for (auto& player : players) {
      writer.write_bytes(player.uuid);
      writer.write_string(player.name);
      writer.write_varint(player.prop_count);
      writer.write_varint(player.gamemode);
      writer.write_varint(player.ping);
      writer.write_bool(player.has_display_name);
    }
  }
};

struct SpawnPlayer {
  static constexpr VarInt ID = 0x05;

  VarInt entity_id;
  UUID player_uuid;

  double x{0};
  double y{0};
  double z{0};

  uint8_t yaw{0};
  uint8_t pitch{0};

  // TODO: Add entity metadata

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_bytes(player_uuid);
    writer.write_double(x);
    writer.write_double(y);
    writer.write_double(z);
    writer.write_byte(yaw);
    writer.write_byte(pitch);
    writer.write_byte(0xFF); // End of entity metadata
  }
};
}
