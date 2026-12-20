#pragma once

#include "world/chunk.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <unordered_map>

namespace world {
class RegionFile {
public:
  static constexpr int REGION_WIDTH = 32;
  static constexpr int CHUNK_COUNT = REGION_WIDTH * REGION_WIDTH;
  static constexpr std::size_t SECTOR_SIZE = 4096;
  static constexpr std::size_t HEADER_SIZE = 2;

  explicit RegionFile(const std::filesystem::path& path);

  std::optional<Chunk> load(int local_x, int local_z);
  void save(int local_x, int local_z, const Chunk& chunk);

private:
  struct Entry {
    uint32_t sector_offset{0};
    uint16_t sector_count{0};
    uint16_t reserved{0}; // For 1 byte exact size for entry
  };

  std::fstream file;
  std::array<Entry, CHUNK_COUNT> entries{};
  std::vector<bool> sector_used;

  static int to_index(int local_x, int local_z);

  void read_header();
  void write_entry(int index);
  uint32_t find_free_sector(uint8_t needed);
};

class ChunkStorage {
public:
  ChunkStorage(std::filesystem::path regions_dir);

  std::optional<Chunk> load(ChunkPos pos);
  void save(ChunkPos pos, const Chunk& chunk);
private:
  std::filesystem::path regions_dir;
  std::unordered_map<ChunkPos, RegionFile, ChunkPosHash> open_regions;

  RegionFile& get_or_open_region(int32_t region_x, int32_t region_z);
};
}
