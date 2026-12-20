#pragma once

#include <cstdint>

namespace world {
constexpr int8_t VERSION = 0;
constexpr int MAX_HEIGHT = 256;
constexpr int SECTION_SIZE = 16;
constexpr int SECTION_COUNT = MAX_HEIGHT / SECTION_SIZE;
constexpr int SECTION_BIOME_COUNT = SECTION_SIZE * SECTION_SIZE;
constexpr int SECTION_BLOCK_COUNT = SECTION_SIZE * SECTION_SIZE * SECTION_SIZE;
}
