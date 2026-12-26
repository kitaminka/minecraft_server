#pragma once

#include "game/player.hpp"
#include "protocol/packets/play_packets.hpp"
#include "protocol/types.hpp"

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace world {
class World;
}

class PlayerManager {
public:
  PlayerManager(world::World& world, int view_distance);

  void add_player(int fd, Player player);
  void spawn_player(int fd);
  void remove_player(int fd);
  void on_chunk_ready(world::ChunkPos pos);

  int32_t get_entity_id_by_fd(int fd);
  Player* get_player_by_fd(int fd);

  int get_player_count();
  void for_each(const std::function<void(Player&)>& fn);

  void handle_packet(int fd, int packet_id, ByteReader& reader);

  void handle_player_position(Player* player, ByteReader& reader);
  void handle_player_look(Player* player, ByteReader& reader);
  void handle_player_position_and_look(Player* player, ByteReader& reader);

  void handle_movement(Player* player, int packet_id, ByteReader& reader);
  void handle_player_digging(ByteReader& reader);
  void handle_player_block_placement(Player* player, ByteReader& reader);

  std::vector<clientbound::PlayerListItem::AddPlayer::Entry> get_player_list();

  template <typename ClientBoundPacket> void broadcast(const ClientBoundPacket& packet, int32_t exclude_entity_id = -1) {
    for (auto& [id, player] : players) {
      if (id == exclude_entity_id) {
        continue;
      }
      player.send_packet(packet);
    }
  }

private:
  world::World& world;
  int view_distance;
  std::unordered_map<int32_t, Player> players;
  std::unordered_map<int, int32_t> fd_to_entity_id;

  static int16_t coord_delta(double new_coord, double old_coord);
  static clientbound::SpawnPlayer make_spawn_packet(const Player& player);
};
