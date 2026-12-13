#include "game/game_server.hpp"
#include "config/config.hpp"
#include "game/player.hpp"
#include "io/timer.hpp"
#include "log/logger.hpp"
#include "protocol/client_session.hpp"
#include "protocol/packets/login_packets.hpp"
#include "protocol/types.hpp"

#include <openssl/evp.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>

GameServer::GameServer(const config::ServerConfig& config, Epoll& epoll)
    : config(config), epoll(epoll), keep_alive_timer(epoll, std::chrono::milliseconds(5000), [this]() { keep_alive_callback(); }) {}

GameServer::~GameServer() { players.clear(); }

void GameServer::keep_alive_callback() {
  for (auto& player : players) {
    player.second.keep_alive();
  }
}

bool GameServer::login_player(ClientSession& session, std::string_view username) {
  UUID uuid = username_to_uuid(username);

  std::string uuid_str = uuid_to_str(uuid);

  clientbound::LoginSuccess response_packet = {.uuid = uuid_str, .username = std::string(username)};
  session.send_packet(response_packet);

  logger::info("Connected player: {} {}", username, uuid_str);
  int32_t entity_id = get_entity_id();
  players.insert({entity_id, Player(session, entity_id, username, uuid)});
  fd_to_entity_id.insert({session.get_fd(), entity_id});

  return true;
}

void GameServer::spawn_player(int fd) {
  auto it = fd_to_entity_id.find(fd);
  if (it == fd_to_entity_id.end())
    return;
  players.at(it->second).spawn();
}

// Can be called without player created
void GameServer::remove_player(int fd) {
  auto it = fd_to_entity_id.find(fd);
  if (it == fd_to_entity_id.end())
    return;
  players.erase(it->second);
  fd_to_entity_id.erase(fd);
}

int32_t GameServer::get_entity_id() { return next_entity_id++; }

void GameServer::player_handle_packet(int fd, int packet_id, ByteReader& reader) {
  auto it_id = fd_to_entity_id.find(fd);
  if (it_id == fd_to_entity_id.end())
    return;

  auto it_player = players.find(it_id->second);
  if (it_player == players.end())
    return;
  it_player->second.handle_packet(packet_id, reader);
}

std::string GameServer::get_status_json() {
  const auto& cfg = config.get_data();

  nlohmann::json status = {
    {"version", {{"name", "1.12.2"}, {"protocol", 340}}},
    {"players", {{"max", cfg.max_players}, {"online", players.size()}, {"sample", nlohmann::json::array()}}},
    {"description", {{"text", cfg.motd}}},
    {"favicon", ""},
    {"enforcesSecureChat", false},
  };

  return status.dump();
}

// https://minecraft.wiki/w/UUID#Player_UUID
UUID GameServer::username_to_uuid(std::string_view username) {
  std::string str = std::format("OfflinePlayer:{}", username);

  UUID uuid;

  EVP_Q_digest(nullptr, "MD5", nullptr, str.c_str(), str.size(), uuid.data(), nullptr);

  uuid[6] = (uuid[6] & 0x0F) | 0x30;
  uuid[8] = (uuid[8] & 0x3F) | 0x80;

  return uuid;
}

std::string GameServer::uuid_to_str(const UUID& uuid) {
  return std::format("{:02x}{:02x}{:02x}{:02x}-"
                     "{:02x}{:02x}-"
                     "{:02x}{:02x}-"
                     "{:02x}{:02x}-"
                     "{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}",
                     uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7], uuid[8], uuid[9], uuid[10], uuid[11], uuid[12],
                     uuid[13], uuid[14], uuid[15]);
}
