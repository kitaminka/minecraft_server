#pragma once

#include <cstdint>

namespace world {
constexpr int8_t VERSION = 0;
constexpr int MAX_HEIGHT = 256;
constexpr int SECTION_SIZE = 16;
constexpr int SECTION_COUNT = MAX_HEIGHT / SECTION_SIZE;
constexpr int SECTION_BIOME_COUNT = SECTION_SIZE * SECTION_SIZE;
constexpr int SECTION_BLOCK_COUNT = SECTION_SIZE * SECTION_SIZE * SECTION_SIZE;

inline int32_t floor_div(int32_t value, int32_t divisor) {
  int32_t q = value / divisor;
  int32_t r = value % divisor;
  if (r != 0 && ((r < 0) != (divisor < 0))) {
    q--;
  }
  return q;
}
}
