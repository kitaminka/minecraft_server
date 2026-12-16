#include "game/player_manager.hpp"
#include "protocol/packets/play_packets.hpp"

#include <cstdint>

void PlayerManager::add_player(int fd, Player player) {
  int32_t entity_id = player.get_entity_id();
  players.emplace(entity_id, std::move(player));
  fd_to_entity_id.insert({fd, entity_id});
}

void PlayerManager::spawn_player(int fd) {
  Player* player = get_player_by_fd(fd);
  if (!player) {
    return;
  }
  player->spawn();

  clientbound::PlayerListItem::AddPlayer add_player_packet;
  add_player_packet.players.push_back({.uuid = player->get_uuid(), .name = player->get_username()});
  broadcast(add_player_packet, player->get_entity_id());

  clientbound::PlayerListItem::AddPlayer full_list_packet;
  full_list_packet.players = get_player_list();
  player->send_packet(full_list_packet);
}

void PlayerManager::remove_player(int fd) {
  Player* player = get_player_by_fd(fd);
  if (!player) return;

  clientbound::PlayerListItem::RemovePlayer remove_player_packet;
  remove_player_packet.players.push_back(player->get_uuid());
  players.erase(player->get_entity_id());
  broadcast(remove_player_packet);
  fd_to_entity_id.erase(fd);
}

int32_t PlayerManager::get_entity_id_by_fd(int fd) {
  auto it_id = fd_to_entity_id.find(fd);
  if (it_id == fd_to_entity_id.end()) {
    return -1;
  }
  return it_id->second;
}

Player* PlayerManager::get_player_by_fd(int fd) {
  int32_t entity_id = get_entity_id_by_fd(fd);
  if (entity_id == -1)
    return nullptr;

  auto it_player = players.find(entity_id);
  if (it_player == players.end()) {
    return nullptr;
  }

  return &it_player->second;
}

int PlayerManager::get_player_count() { return players.size(); }

void PlayerManager::for_each(const std::function<void(Player& player)>& fn) {
  for (auto& [id, player] : players) {
    fn(player);
  }
}

std::vector<clientbound::PlayerListItem::AddPlayer::Entry> PlayerManager::get_player_list() {
  std::vector<clientbound::PlayerListItem::AddPlayer::Entry> player_entries;

  for (auto& [id, player] : players) {
    player_entries.push_back({.uuid = player.get_uuid(), .name = player.get_username()});
  }

  return player_entries;
}
