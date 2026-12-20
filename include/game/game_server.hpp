#pragma once

#include "config/config.hpp"
#include "game/player_manager.hpp"
#include "io/timer.hpp"
#include "protocol/client_session.hpp"
#include "protocol/types.hpp"
#include "world/world.hpp"

#include <cstdint>
#include <string_view>

class GameServer {
public:
  GameServer(const config::ServerConfig& config, Epoll& epoll);

  bool login_player(ClientSession& session, std::string_view nickname);
  void spawn_player(int fd);
  void remove_player(int fd);

  void player_handle_packet(int fd, int packet_id, ByteReader& reader);
  std::string get_status_json();

  static UUID username_to_uuid(std::string_view username);
  static std::string uuid_to_str(const UUID& uuid);

private:
  const config::ServerConfig& config;

  world::World world;

  PlayerManager player_manager;
  Timer keep_alive_timer;

  int32_t next_entity_id{0};

  int32_t get_entity_id();

  void keep_alive_callback();
};
