#include "config/config.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace config;

namespace {
// Removes all spaces, tabs and CR symbols (just in case of editing config file from Windows) from start and end
std::string_view trim(std::string_view sv) {
  while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
    sv.remove_prefix(1);
  }
  while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r')) {
    sv.remove_suffix(1);
  }
  return sv;
}
}

ServerConfig ServerConfig::load_or_create() {
  std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe").parent_path() / CONFIG_FILE;

  ServerConfig config(std::move(path));

  if (std::filesystem::exists(config.path)) {
    config.load();
  } else {
    config.save();
  }

  return config;
}

const ConfigData& ServerConfig::get_data() const { return data; }

ServerConfig::ServerConfig(std::filesystem::path path) : path(std::move(path)) {}

void ServerConfig::load() {
  std::ifstream file(path);
  if (!file) {
    throw std::runtime_error(std::format("Failed to open server config: {}", path.string()));
  }

  ConfigData new_data;
  std::string line;
  std::size_t line_num{0};

  while (std::getline(file, line)) {
    line_num++;

    std::string_view view = trim(line);

    if (view.empty() || view.starts_with('#')) {
      continue;
    }

    const auto eq = view.find('=');
    if (eq == std::string_view::npos) {
      throw std::runtime_error(std::format("Invalid config line {} (missing '='): {}", line_num, view));
    }

    std::string_view key = trim(view.substr(0, eq));
    std::string_view value = trim(view.substr(eq + 1));

    if (key == "port") {
      new_data.port = std::stoi(std::string(value));
    } else if (key == "max_players") {
      new_data.max_players = std::stoi(std::string(value));
    } else if (key == "view_distance") {
      new_data.view_distance = std::stoi(std::string(value));
    } else if (key == "motd") {
      new_data.motd = value;
    } else if (key == "debug_log") {
      new_data.debug_log = value == "1";
    } else {
      throw std::runtime_error(std::format("Unknown key '{}' in server config on line {}", key, line_num));
    }
  }

  data = std::move(new_data);
}

void ServerConfig::save() const {
  std::ofstream file(path);
  if (!file) {
    throw std::runtime_error(std::format("Failed to open server config: {}", path.string()));
  }

  file << "# Minecraft server configuration" << '\n';
  file << "port=" << data.port << '\n';
  file << "max_players=" << data.max_players << '\n';
  file << "view_distance=" << data.view_distance << '\n';
  file << "motd=" << data.motd << '\n';
  file << "debug_log=" << data.debug_log << '\n';
}
