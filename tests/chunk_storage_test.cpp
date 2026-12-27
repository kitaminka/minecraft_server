#include "world/chunk.hpp"
#include "world/chunk_storage.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>

namespace {
class TempDir {
public:
  TempDir() {
    static std::atomic<uint64_t> counter{0};
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() / ("ms_test_" + std::to_string(stamp) + "_" + std::to_string(counter++));
    std::filesystem::create_directories(path);
  }

  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  const std::filesystem::path& get() const { return path; }

private:
  std::filesystem::path path;
};

world::Chunk make_chunk_with_sections(uint8_t biome, int section_count, uint16_t base_block) {
  world::Chunk chunk;
  chunk.biomes.fill(biome);
  for (int i = 0; i < section_count; i++) {
    chunk.sections[i] = std::make_unique<world::ChunkSection>();
    chunk.sections[i]->blocks[0] = static_cast<uint16_t>(base_block + i);
  }
  return chunk;
}
}

TEST(RegionFileTest, CreatesHeaderAndReturnsNulloptForMissingChunk) {
  TempDir dir;
  const auto region_path = dir.get() / "r.0.0.mcr";

  world::RegionFile region(region_path);
  ASSERT_TRUE(std::filesystem::exists(region_path));
  EXPECT_EQ(std::filesystem::file_size(region_path), world::RegionFile::HEADER_SIZE);
  EXPECT_FALSE(region.load(0, 0).has_value());
  EXPECT_FALSE(region.load(31, 31).has_value());
}

TEST(RegionFileTest, RejectsOutOfRangeLocalCoords) {
  TempDir dir;
  world::RegionFile region(dir.get() / "r.0.0.mcr");

  world::Chunk chunk;
  EXPECT_THROW(region.load(-1, 0), std::out_of_range);
  EXPECT_THROW(region.load(0, 32), std::out_of_range);
  EXPECT_THROW(region.save(32, 0, chunk), std::out_of_range);
  EXPECT_THROW(region.save(0, -1, chunk), std::out_of_range);
}

TEST(RegionFileTest, SaveLoadOverwriteAndReopenPersistData) {
  TempDir dir;
  const auto region_path = dir.get() / "r.0.0.mcr";

  {
    world::RegionFile region(region_path);
    region.save(1, 2, make_chunk_with_sections(3, 1, 100));
    region.save(5, 6, make_chunk_with_sections(9, 1, 200));

    region.save(1, 2, make_chunk_with_sections(7, 2, 300));
    region.save(1, 2, make_chunk_with_sections(11, 1, 400));
  }

  world::RegionFile reopened(region_path);
  const auto first = reopened.load(1, 2);
  ASSERT_TRUE(first.has_value());
  EXPECT_EQ(first->biomes[0], 11);
  ASSERT_NE(first->sections[0], nullptr);
  EXPECT_EQ(first->sections[0]->blocks[0], 400);
  EXPECT_EQ(first->sections[1], nullptr);

  const auto second = reopened.load(5, 6);
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(second->biomes[0], 9);
  ASSERT_NE(second->sections[0], nullptr);
  EXPECT_EQ(second->sections[0]->blocks[0], 200);
}

TEST(ChunkStorageTest, LoadMissingRegionDoesNotCreateFile) {
  TempDir dir;
  const auto regions_dir = dir.get() / "regions";
  world::ChunkStorage storage(regions_dir);

  EXPECT_TRUE(std::filesystem::exists(regions_dir));
  EXPECT_FALSE(storage.load({.x = 0, .z = 0}).has_value());
  EXPECT_FALSE(std::filesystem::exists(regions_dir / "r.0.0.mcr"));
}

TEST(ChunkStorageTest, SaveAndLoadAcrossPositiveAndNegativeRegions) {
  TempDir dir;
  const auto regions_dir = dir.get() / "regions";

  const world::ChunkPos positions[] = {
      {.x = 0, .z = 0},
      {.x = -1, .z = -1},
      {.x = 32, .z = 0},
      {.x = -33, .z = 31},
  };

  {
    world::ChunkStorage storage(regions_dir);
    for (std::size_t i = 0; i < std::size(positions); i++) {
      storage.save(positions[i], make_chunk_with_sections(static_cast<uint8_t>(i + 1), 1, static_cast<uint16_t>(50 + i)));
    }
  }

  EXPECT_TRUE(std::filesystem::exists(regions_dir / "r.0.0.mcr"));
  EXPECT_TRUE(std::filesystem::exists(regions_dir / "r.-1.-1.mcr"));
  EXPECT_TRUE(std::filesystem::exists(regions_dir / "r.1.0.mcr"));
  EXPECT_TRUE(std::filesystem::exists(regions_dir / "r.-2.0.mcr"));

  world::ChunkStorage reopened(regions_dir);
  for (std::size_t i = 0; i < std::size(positions); i++) {
    const auto loaded = reopened.load(positions[i]);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->biomes[0], static_cast<uint8_t>(i + 1));
    ASSERT_NE(loaded->sections[0], nullptr);
    EXPECT_EQ(loaded->sections[0]->blocks[0], static_cast<uint16_t>(50 + i));
  }
}
