#pragma once

#include "protocol/byte_reader.hpp"
#include "protocol/client_session.hpp"
#include "protocol/types.hpp"
#include "world/chunk.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>

namespace world {
class World;
}

class Player {
public:
  struct Location {
    double x{8};
    double y{40};
    double z{8};
    float yaw{0};
    float pitch{0};
  };

  Player(ClientSession& session, int32_t entity_id, std::string_view username, UUID uuid);

  void spawn();
  void update_chunks(world::World& world, int view_distance);
  bool needs_chunk(world::ChunkPos pos, int view_distance) const;
  void send_chunk(world::ChunkPos pos, const world::Chunk& chunk);

  void keep_alive();

  int32_t get_entity_id() const;
  UUID get_uuid() const;
  std::string get_username() const;
  Location get_location() const;

  template <typename ClientBoundPacket> void send_packet(const ClientBoundPacket& packet) { session.send_packet(packet); }

  void handle_keep_alive(ByteReader& reader);

  void handle_player_position(ByteReader& reader);
  void handle_player_look(ByteReader& reader);
  void handle_player_position_and_look(ByteReader& reader);

private:
  static constexpr int KEEP_ALIVE_SECONDS = 30;

  int32_t entity_id;
  std::string username;
  UUID uuid;

  Location location;

  std::optional<world::ChunkPos> last_chunk_pos;
  std::unordered_set<world::ChunkPos, world::ChunkPosHash> loaded_chunks;

  std::chrono::steady_clock::time_point last_keep_alive{std::chrono::steady_clock::now()};
  bool keep_alive_replied{true};

  ClientSession& session;

  static world::ChunkPos to_chunk_pos(double x, double z);
  int64_t to_timestamp(std::chrono::steady_clock::time_point time);

  void send_keep_alive(std::chrono::steady_clock::time_point now);
};
