#pragma once

#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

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
    return {.x = reader.read_double(), .feet_y = reader.read_double(), .z = reader.read_double(), .on_ground = reader.read_bool()};
  }
};

struct PlayerLook {
  static constexpr VarInt ID = 0x0F;

  float yaw{0};
  float pitch{0};
  bool on_ground{true};

  static PlayerLook read(ByteReader& reader) {
    return {.yaw = reader.read_float(), .pitch = reader.read_float(), .on_ground = reader.read_bool()};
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

struct PlayerDigging {
  static constexpr VarInt ID = 0x14;

  VarInt status{0};
  BlockPos location;
  uint8_t face{0};

  static PlayerDigging read(ByteReader& reader) {
    return {.status = reader.read_varint(), .location = reader.read_position(), .face = reader.read_byte()};
  }
};

struct HeldItemChange {
  static constexpr VarInt ID = 0x1A;

  int16_t slot{0};

  static HeldItemChange read(ByteReader& reader) { return {.slot = reader.read_short()}; }
};

struct CreativeInventoryAction {
  static constexpr VarInt ID = 0x1B;

  int16_t slot{0};
  int16_t item_id{-1};
  uint8_t item_count{0};
  int16_t item_damage{0};

  static CreativeInventoryAction read(ByteReader& reader) {
    CreativeInventoryAction packet;
    packet.slot = reader.read_short();
    packet.item_id = reader.read_short();
    if (packet.item_id != -1) {
      packet.item_count = reader.read_byte();
      packet.item_damage = reader.read_short();
    }
    return packet;
  }
};

struct PlayerBlockPlacement {
  static constexpr VarInt ID = 0x1F;

  BlockPos location;
  VarInt face{0};
  VarInt hand{0};
  float cursor_x{0};
  float cursor_y{0};
  float cursor_z{0};

  static PlayerBlockPlacement read(ByteReader& reader) {
    return {.location = reader.read_position(),
            .face = reader.read_varint(),
            .hand = reader.read_varint(),
            .cursor_x = reader.read_float(),
            .cursor_y = reader.read_float(),
            .cursor_z = reader.read_float()};
  }
};
}

namespace clientbound {
struct JoinGame {
  static constexpr VarInt ID = 0x23;

  enum class Dimension { Nether = -1, Overworld = 0, End = 1 };
  enum class Difficulty { Peaceful, Easy, Normal, Hard };

  int32_t entity_id;
  Gamemode gamemode{Gamemode::Survival};
  Dimension dimension{Dimension::Overworld};
  Difficulty difficulty{Difficulty::Peaceful};
  uint8_t max_players{0};
  std::string level_type{"default"};
  bool reduced_debug_info{false};

  void write(ByteWriter& writer) const {
    writer.write_int(entity_id);
    writer.write_byte(static_cast<uint8_t>(gamemode));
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

struct UnloadChunk {
  static constexpr VarInt ID = 0x1D;

  int32_t chunk_x{0};
  int32_t chunk_z{0};

  void write(ByteWriter& writer) const {
    writer.write_int(chunk_x);
    writer.write_int(chunk_z);
  }
};

namespace PlayerListItem {
enum class Action : VarInt { AddPlayer, UpdateGamemode, UpdateLatency, UpdateDisplayName, RemovePlayer };

struct AddPlayer {
  static constexpr VarInt ID = 0x2E;

  struct Entry {
    UUID uuid;
    std::string name;
    Gamemode gamemode{Gamemode::Survival};
    VarInt ping{0};
    bool has_display_name{false};
  };
  std::vector<Entry> players;

  void write(ByteWriter& writer) const {
    writer.write_varint(VarInt(Action::AddPlayer));
    writer.write_varint(players.size());
    for (const auto& p : players) {
      writer.write_bytes(p.uuid);
      writer.write_string(p.name);
      writer.write_varint(0); // prop_count
      writer.write_varint(static_cast<VarInt>(p.gamemode));
      writer.write_varint(p.ping);
      writer.write_bool(p.has_display_name);
    }
  }
};

struct RemovePlayer {
  static constexpr VarInt ID = 0x2E;

  std::vector<UUID> players;

  void write(ByteWriter& writer) const {
    writer.write_varint(VarInt(Action::RemovePlayer));
    writer.write_varint(players.size());
    for (const auto& uuid : players) {
      writer.write_bytes(uuid);
    }
  }
};
}

struct SpawnPlayer {
  static constexpr VarInt ID = 0x05;

  VarInt entity_id;
  UUID player_uuid;

  double x{0};
  double y{0};
  double z{0};

  Angle yaw{0};
  Angle pitch{0};

  // TODO: Add entity metadata

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_bytes(player_uuid);
    writer.write_double(x);
    writer.write_double(y);
    writer.write_double(z);
    writer.write_angle(yaw);
    writer.write_angle(pitch);
    writer.write_byte(0xFF); // End of entity metadata
  }
};

struct DestroyEntities {
  static constexpr VarInt ID = 0x32;

  std::vector<VarInt> entity_ids;

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_ids.size());
    for (VarInt entity_id : entity_ids) {
      writer.write_varint(entity_id);
    }
  }
};

struct EntityRelativeMove {
  static constexpr VarInt ID = 0x26;

  VarInt entity_id;

  int16_t delta_x{0};
  int16_t delta_y{0};
  int16_t delta_z{0};

  bool on_ground{true};

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_short(delta_x);
    writer.write_short(delta_y);
    writer.write_short(delta_z);
    writer.write_bool(on_ground);
  }
};

struct EntityLook {
  static constexpr VarInt ID = 0x28;

  VarInt entity_id;

  Angle yaw{0};
  Angle pitch{0};

  bool on_ground{true};

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_angle(yaw);
    writer.write_angle(pitch);
    writer.write_bool(on_ground);
  }
};

struct EntityLookAndRelativeMove {
  static constexpr VarInt ID = 0x27;

  VarInt entity_id;

  int16_t delta_x{0};
  int16_t delta_y{0};
  int16_t delta_z{0};

  Angle yaw{0};
  Angle pitch{0};

  bool on_ground{true};

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_short(delta_x);
    writer.write_short(delta_y);
    writer.write_short(delta_z);
    writer.write_angle(yaw);
    writer.write_angle(pitch);
    writer.write_bool(on_ground);
  }
};

struct EntityHeadLook {
  static constexpr VarInt ID = 0x36;

  VarInt entity_id;
  Angle head_yaw{0};

  void write(ByteWriter& writer) const {
    writer.write_varint(entity_id);
    writer.write_angle(head_yaw);
  }
};

struct BlockChange {
  static constexpr VarInt ID = 0x0B;

  BlockPos location;
  VarInt block_id{0};

  void write(ByteWriter& writer) const {
    writer.write_position(location);
    writer.write_varint(block_id);
  }
};
}
