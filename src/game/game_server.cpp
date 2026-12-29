#include "game/game_server.hpp"
#include "config/config.hpp"
#include "game/player.hpp"
#include "io/timer.hpp"
#include "logger/logger.hpp"
#include "protocol/client_session.hpp"
#include "protocol/packets/login_packets.hpp"
#include "protocol/types.hpp"

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

#include <chrono>
#include <cstdint>
#include <filesystem>

GameServer::GameServer(const config::ServerConfig& config, Epoll& epoll)
    : config(config), world(std::filesystem::read_symlink("/proc/self/exe").parent_path() / "world" / "regions", epoll,
                            [this](world::ChunkPos pos) { player_manager.on_chunk_ready(pos); }),
      player_manager(world, config.get_data().view_distance),
      keep_alive_timer(epoll, std::chrono::milliseconds(5000), [this]() { keep_alive_callback(); }) {}

void GameServer::keep_alive_callback() {
  player_manager.for_each([](Player& player) { player.keep_alive(); });
}

bool GameServer::login_player(ClientSession& session, std::string_view username) {
  int max_players = config.get_data().max_players;
  if (player_manager.get_player_count() >= max_players) {
    logger::info("Rejected player {}: server is full ({} max)", username, max_players);
    nlohmann::json reason = {{"text", "Server is full"}};
    session.send_packet(clientbound::Disconnect{.reason = reason.dump()});
    return false;
  }

  UUID uuid = username_to_uuid(username);

  std::string uuid_str = uuid_to_str(uuid);

  clientbound::LoginSuccess response_packet = {.uuid = uuid_str, .username = std::string(username)};
  session.send_packet(response_packet);

  logger::info("Connected player: {} {}", username, uuid_str);
  int32_t entity_id = get_entity_id();
  player_manager.add_player(session.get_fd(), Player(session, entity_id, username, uuid));

  return true;
}

void GameServer::spawn_player(int fd) { player_manager.spawn_player(fd); }

// Can be called without player created
// TODO: Maybe fix this
void GameServer::remove_player(int fd) { player_manager.remove_player(fd); }

int32_t GameServer::get_entity_id() { return next_entity_id++; }

void GameServer::player_handle_packet(int fd, int packet_id, ByteReader& reader) { player_manager.handle_packet(fd, packet_id, reader); }

std::string GameServer::get_status_json() {
  const auto& cfg = config.get_data();

  nlohmann::json status = {
      {"version", {{"name", "1.12.2"}, {"protocol", 340}}},
      {"players",
       {{"max", cfg.max_players},
        {"online", player_manager.get_player_count()},
        {"sample", nlohmann::json::array()}}}, // TODO: Display player sample
      {"description", {{"text", cfg.motd}}},
      {"favicon", ""},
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
