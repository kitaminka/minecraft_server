#pragma once

#include "world/chunk.hpp"
#include "world/chunk_storage.hpp"

#include <filesystem>
#include <unordered_map>

namespace world {
class World {
public:
  explicit World(std::filesystem::path regions_dir);

  const Chunk& get_chunk(int chunk_x, int chunk_z);
  void save_chunk(ChunkPos pos);
  void save_all();
  static EncodedChunk encode_chunk(const Chunk& chunk);

private:
  ChunkStorage storage;
  std::unordered_map<ChunkPos, Chunk, ChunkPosHash> loaded_chunks;

  static Chunk generate_chunk(int chunk_x, int chunk_z);
};
}
