#pragma once

#include "world/chunk.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <unordered_map>
#include <vector>

namespace world {
class RegionFile {
public:
  static constexpr int REGION_WIDTH = 32;
  static constexpr int CHUNK_COUNT = REGION_WIDTH * REGION_WIDTH;
  static constexpr std::size_t SECTOR_SIZE = 4096;
  static constexpr std::size_t HEADER_SECTORS = 2;
  static constexpr std::size_t HEADER_SIZE = HEADER_SECTORS * SECTOR_SIZE;
  static constexpr std::size_t ENTRY_SIZE = 8;

  explicit RegionFile(const std::filesystem::path& path);

  std::optional<Chunk> load(int local_x, int local_z);
  void save(int local_x, int local_z, const Chunk& chunk);

private:
  struct Entry {
    uint32_t sector_offset{0};
    uint16_t sector_count{0};
    uint16_t reserved{0}; // Pad entry to exact 8 bytes on disk
  };

  std::filesystem::path path;
  std::fstream file;
  std::array<Entry, CHUNK_COUNT> entries{};
  std::vector<bool> sector_used;

  static int to_index(int local_x, int local_z);
  static void validate_local_coords(int local_x, int local_z);

  void read_header();
  void write_entry(int index);
  uint32_t find_free_sector(uint16_t needed);
  void mark_sectors(uint32_t offset, uint16_t count, bool used);
};

class ChunkStorage {
public:
  explicit ChunkStorage(std::filesystem::path regions_dir);

  std::optional<Chunk> load(ChunkPos pos);
  void save(ChunkPos pos, const Chunk& chunk);

private:
  std::filesystem::path regions_dir;
  std::unordered_map<ChunkPos, RegionFile, ChunkPosHash> open_regions;

  std::filesystem::path get_region_path(int32_t region_x, int32_t region_z) const;
  RegionFile& get_or_open_region(int32_t region_x, int32_t region_z);
};
}
