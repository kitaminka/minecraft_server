#pragma once

#include <array>
#include <cstdint>

using VarInt = int32_t;
using Angle = float; // Casted to uint8_t before sending, used only in clientbound packets
using UUID = std::array<uint8_t, 16>;
