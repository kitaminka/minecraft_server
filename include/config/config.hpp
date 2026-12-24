#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace config {
struct ConfigData {
  uint16_t port{25565};
  int max_players{20};
  int view_distance{10};
  std::string motd = "1.12.2 server";
  bool debug_log = false;
};

class ServerConfig {
public:
  static ServerConfig load_or_create();

  const ConfigData& get_data() const;

private:
  static constexpr std::string_view CONFIG_FILE = "server.conf";

  std::filesystem::path path;
  ConfigData data;

  ServerConfig(std::filesystem::path path);

  void load();
  void save() const;
};
}
