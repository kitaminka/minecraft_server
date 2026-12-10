#pragma once

#include <array>
#include <cstdint>
#include <string>

using VarInt = int32_t;
using UUID = std::array<uint8_t, 16>;

struct ListPlayer {
  UUID uuid;
  std::string name;
  VarInt prop_count{0};
  VarInt gamemode{0};
  VarInt ping{0};
  bool has_display_name{false};
};
