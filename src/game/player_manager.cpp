#include "game/player_manager.hpp"
#include "game/player.hpp"
#include "logger/logger.hpp"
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

  clientbound::SpawnPlayer spawn_player_packet;
  spawn_player_packet.player_uuid = player->get_uuid();
  spawn_player_packet.entity_id = player->get_entity_id();
  const Player::Location& position = player->get_location();
  spawn_player_packet.x = position.x;
  spawn_player_packet.y = position.y;
  spawn_player_packet.z = position.z;
  spawn_player_packet.pitch = position.pitch;
  spawn_player_packet.yaw = position.yaw;
  broadcast(spawn_player_packet, player->get_entity_id());

  clientbound::PlayerListItem::AddPlayer full_list_packet;
  full_list_packet.players = get_player_list();
  player->send_packet(full_list_packet);

  for (auto& [id, other_player] : players) {
    if (id == player->get_entity_id()) continue;
    clientbound::SpawnPlayer spawn_player_packet;
    spawn_player_packet.player_uuid = other_player.get_uuid();
    spawn_player_packet.entity_id = other_player.get_entity_id();
    const Player::Location& position = other_player.get_location();
    spawn_player_packet.x = position.x;
    spawn_player_packet.y = position.y;
    spawn_player_packet.z = position.z;
    spawn_player_packet.pitch = position.pitch;
    spawn_player_packet.yaw = position.yaw;
    player->send_packet(spawn_player_packet);
  }
}

void PlayerManager::handle_packet(int fd, int packet_id, ByteReader& reader) {
  auto player = get_player_by_fd(fd);
  if (!player) {
    return;
  }

  switch (packet_id) {
  case serverbound::KeepAlive::ID:
    player->handle_keep_alive(reader);
    break;
  case serverbound::PlayerPosition::ID:
    handle_player_position(player, reader);
    break;
  case serverbound::PlayerLook::ID:
    handle_player_look(player, reader);
    break;
  case serverbound::PlayerPositionAndLook::ID:
    handle_player_position_and_look(player, reader);
    break;
  }
}

void handle_movement(Player* player, int packet_id, ByteReader& reader) {
  Player::Location old_location = player->get_location();

  switch (packet_id) {
  case serverbound::PlayerPosition::ID:
    player->handle_player_position(reader);
    break;
  case serverbound::PlayerLook::ID:
    player->handle_player_look(reader);
    break;
  case serverbound::PlayerPositionAndLook::ID:
    player->handle_player_position_and_look(reader);
    break;
  }
}

void PlayerManager::handle_player_position(Player* player, ByteReader& reader) {
  Player::Location old_pos = player->get_location();
  player->handle_player_position(reader);
  const Player::Location& new_pos = player->get_location();

  clientbound::EntityLookAndRelativeMove move_packet;
  move_packet.entity_id = player->get_entity_id();
  move_packet.delta_x = (new_pos.x * 32 - old_pos.x * 32) * 128;
  move_packet.delta_y = (new_pos.y * 32 - old_pos.y * 32) * 128;
  move_packet.delta_z = (new_pos.z * 32 - old_pos.z * 32) * 128;
  move_packet.pitch = static_cast<uint8_t>(new_pos.pitch * 256.0f / 360.0f);
  move_packet.yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(move_packet, player->get_entity_id());

  clientbound::EntityHeadLook head_packet;
  head_packet.entity_id = player->get_entity_id();
  head_packet.head_yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(head_packet, player->get_entity_id());
}

void PlayerManager::handle_player_look(Player* player, ByteReader& reader) {
  Player::Location old_pos = player->get_location();
  player->handle_player_look(reader);
  const Player::Location& new_pos = player->get_location();

  clientbound::EntityLookAndRelativeMove move_packet;
  move_packet.entity_id = player->get_entity_id();
  move_packet.delta_x = (new_pos.x * 32 - old_pos.x * 32) * 128;
  move_packet.delta_y = (new_pos.y * 32 - old_pos.y * 32) * 128;
  move_packet.delta_z = (new_pos.z * 32 - old_pos.z * 32) * 128;
  move_packet.pitch = static_cast<uint8_t>(new_pos.pitch * 256.0f / 360.0f);
  move_packet.yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(move_packet, player->get_entity_id());

  clientbound::EntityHeadLook head_packet;
  head_packet.entity_id = player->get_entity_id();
  head_packet.head_yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(head_packet, player->get_entity_id());
}

void PlayerManager::handle_player_position_and_look(Player* player, ByteReader& reader) {
  Player::Location old_pos = player->get_location();
  player->handle_player_position_and_look(reader);
  const Player::Location& new_pos = player->get_location();

  clientbound::EntityLookAndRelativeMove move_packet;
  move_packet.entity_id = player->get_entity_id();
  move_packet.delta_x = (new_pos.x * 32 - old_pos.x * 32) * 128;
  move_packet.delta_y = (new_pos.y * 32 - old_pos.y * 32) * 128;
  move_packet.delta_z = (new_pos.z * 32 - old_pos.z * 32) * 128;
  move_packet.pitch = static_cast<uint8_t>(new_pos.pitch * 256.0f / 360.0f);
  move_packet.yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(move_packet, player->get_entity_id());

  clientbound::EntityHeadLook head_packet;
  head_packet.entity_id = player->get_entity_id();
  head_packet.head_yaw = static_cast<uint8_t>(new_pos.yaw * 256.0f / 360.0f);
  broadcast(head_packet, player->get_entity_id());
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
