#include "application.hpp"
#include "config/config.hpp"
#include "game/game_server.hpp"
#include "io/signal_handler.hpp"
#include "log/logger.hpp"
#include "network/tcp_connection.hpp"
#include "network/tcp_server.hpp"
#include "protocol/client_session.hpp"

Application::Application()
    : config(config::ServerConfig::load_or_create()), epoll(), signal_handler(epoll), game_server(config, epoll),
      tcp_server(epoll, config.get_data().port, create_tcp_server_callbacks()) {}

void Application::start() {
  logger::start_logger(config.get_data().debug_log);
  tcp_server.start();
  epoll.start_loop();
}

TcpServer::Callbacks Application::create_tcp_server_callbacks() {
  return {
      .on_connect =
          [this](TcpConnection& connection) { sessions.try_emplace(connection.ufd.get_fd(), connection, client_session_callbacks); },
      .on_data =
          [this](int fd, std::span<const uint8_t> data) {
            auto it = sessions.find(fd);
            return it != sessions.end() ? it->second.on_data(data) : 0;
          },
      .on_disconnect =
          [this](int fd) {
            game_server.remove_player(fd);
            sessions.erase(fd);
          },
  };
}

ClientSession::Callbacks Application::create_client_session_callbacks() {
  return {
      .on_status_request = [this]() { return game_server.get_status_json(); },
      .on_play_start = [this](int fd) { game_server.spawn_player(fd); },
      .on_login_packet = [this](ClientSession& session, std::string_view username) { return game_server.login_player(session, username); },
      .on_play_packet = [this](int fd, int packet_id, ByteReader& reader) { game_server.player_handle_packet(fd, packet_id, reader); }};
}
