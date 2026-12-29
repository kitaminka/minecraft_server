#include "game/player_manager.hpp"
#include "game/player.hpp"
#include "protocol/packets/play_packets.hpp"
#include "world/world.hpp"

#include <cstdint>

PlayerManager::PlayerManager(world::World& world, int view_distance) : world(world), view_distance(view_distance) {}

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
  player->update_chunks(world, view_distance);

  clientbound::PlayerListItem::AddPlayer add_player_packet;
  add_player_packet.players.push_back({.uuid = player->get_uuid(), .name = player->get_username(), .gamemode = Gamemode::Creative});
  broadcast(add_player_packet, player->get_entity_id());

  broadcast(make_spawn_packet(*player), player->get_entity_id());

  clientbound::PlayerListItem::AddPlayer full_list_packet;
  full_list_packet.players = get_player_list();
  player->send_packet(full_list_packet);

  for (auto& [id, other_player] : players) {
    if (id == player->get_entity_id()) {
      continue;
    }
    player->send_packet(make_spawn_packet(other_player));
  }
}

void PlayerManager::on_chunk_ready(world::ChunkPos pos) {
  const world::Chunk* chunk = world.get_loaded_chunk(pos);
  if (!chunk) {
    return;
  }

  for (auto& [id, player] : players) {
    if (player.needs_chunk(pos, view_distance)) {
      player.send_chunk(pos, *chunk);
    }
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
  case serverbound::PlayerLook::ID:
  case serverbound::PlayerPositionAndLook::ID:
    handle_movement(player, packet_id, reader);
    break;
  case serverbound::PlayerDigging::ID:
    handle_player_digging(reader);
    break;
  case serverbound::PlayerBlockPlacement::ID:
    handle_player_block_placement(player, reader);
    break;
  case serverbound::HeldItemChange::ID:
    player->handle_held_item_change(reader);
    break;
  case serverbound::CreativeInventoryAction::ID:
    player->handle_creative_inventory_action(reader);
    break;
  }
}

void PlayerManager::handle_movement(Player* player, int packet_id, ByteReader& reader) {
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

  const Player::Location& new_location = player->get_location();
  if (packet_id == serverbound::PlayerPosition::ID || packet_id == serverbound::PlayerPositionAndLook::ID) {
    player->update_chunks(world, view_distance);
  }

  // TODO: Implement on_ground
  if (packet_id == serverbound::PlayerPosition::ID) {
    clientbound::EntityRelativeMove movement_packet{.entity_id = player->get_entity_id(),
                                                    .delta_x = coord_delta(new_location.x, old_location.x),
                                                    .delta_y = coord_delta(new_location.y, old_location.y),
                                                    .delta_z = coord_delta(new_location.z, old_location.z)};
    broadcast(movement_packet, player->get_entity_id());
  } else if (packet_id == serverbound::PlayerLook::ID) {
    clientbound::EntityLook movement_packet{.entity_id = player->get_entity_id(), .yaw = new_location.yaw, .pitch = new_location.pitch};
    broadcast(movement_packet, player->get_entity_id());
  } else if (packet_id == serverbound::PlayerPositionAndLook::ID) {
    clientbound::EntityLookAndRelativeMove movement_packet{.entity_id = player->get_entity_id(),
                                                           .delta_x = coord_delta(new_location.x, old_location.x),
                                                           .delta_y = coord_delta(new_location.y, old_location.y),
                                                           .delta_z = coord_delta(new_location.z, old_location.z),
                                                           .yaw = new_location.yaw,
                                                           .pitch = new_location.pitch};
    broadcast(movement_packet, player->get_entity_id());
  }

  clientbound::EntityHeadLook head_packet{.entity_id = player->get_entity_id(), .head_yaw = new_location.yaw};
  broadcast(head_packet, player->get_entity_id());
}

void PlayerManager::handle_player_digging(ByteReader& reader) {
  auto packet = serverbound::PlayerDigging::read(reader);
  if (packet.status != 0) {
    return;
  }

  if (world.set_block(packet.location, 0)) {
    broadcast(clientbound::BlockChange{.location = packet.location, .block_id = 0});
  }
}

void PlayerManager::handle_player_block_placement(Player* player, ByteReader& reader) {
  auto packet = serverbound::PlayerBlockPlacement::read(reader);
  if (packet.hand != 0) {
    return;
  }

  uint16_t block_state = player->get_held_block();
  if (block_state == 0) {
    return;
  }

  BlockPos target = packet.location;
  switch (packet.face) {
  case 0:
    target.y -= 1;
    break;
  case 1:
    target.y += 1;
    break;
  case 2:
    target.z -= 1;
    break;
  case 3:
    target.z += 1;
    break;
  case 4:
    target.x -= 1;
    break;
  case 5:
    target.x += 1;
    break;
  default:
    return;
  }

  if (world.set_block(target, block_state)) {
    broadcast(clientbound::BlockChange{.location = target, .block_id = block_state});
  }
}

void PlayerManager::remove_player(int fd) {
  Player* player = get_player_by_fd(fd);
  if (!player)
    return;

  int32_t entity_id = player->get_entity_id();

  clientbound::PlayerListItem::RemovePlayer remove_player_packet;
  remove_player_packet.players.push_back(player->get_uuid());

  clientbound::DestroyEntities destroy_entities_packet;
  destroy_entities_packet.entity_ids.push_back(entity_id);

  players.erase(entity_id);
  broadcast(destroy_entities_packet);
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
    player_entries.push_back({.uuid = player.get_uuid(), .name = player.get_username(), .gamemode = Gamemode::Creative});
  }

  return player_entries;
}

int16_t PlayerManager::coord_delta(double new_coord, double old_coord) {
  return static_cast<int16_t>((new_coord * 32.0 - old_coord * 32.0) * 128.0);
}

clientbound::SpawnPlayer PlayerManager::make_spawn_packet(const Player& player) {
  const Player::Location& location = player.get_location();
  return clientbound::SpawnPlayer{.entity_id = player.get_entity_id(),
                                  .player_uuid = player.get_uuid(),
                                  .x = location.x,
                                  .y = location.y,
                                  .z = location.z,
                                  .yaw = location.yaw,
                                  .pitch = location.pitch};
}
