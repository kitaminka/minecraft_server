#pragma once

#include "world/chunk.hpp"

namespace world {
class World {
public:
  static Chunk get_chunk(int chunk_x, int chunk_y);
  static EncodedChunk encode_chunk(const Chunk& chunk);
};
}
