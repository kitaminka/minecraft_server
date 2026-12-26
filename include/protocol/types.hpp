#pragma once

#include <array>
#include <cstdint>

using VarInt = int32_t;
// Casted to uint8_t before sending, used only in clientbound packets
using Angle = float;
using UUID = std::array<uint8_t, 16>;

enum class Gamemode { Survival, Creative, Adventure, Spectator };

struct BlockPos {
  int32_t x{0};
  int32_t y{0};
  int32_t z{0};
};
