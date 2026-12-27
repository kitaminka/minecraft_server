#include "world/chunk.hpp"
#include "world/constants.hpp"

#include <gtest/gtest.h>
#include <memory>
#include <unordered_set>

TEST(ChunkTest, DefaultChunkHasPlainsBiomesAndEmptySections) {
  world::Chunk chunk;
  EXPECT_EQ(chunk.biomes[0], 1);
  EXPECT_EQ(chunk.biomes[255], 1);
  for (const auto& section : chunk.sections) {
    EXPECT_EQ(section, nullptr);
  }
}

TEST(ChunkTest, ClonePerformsDeepCopy) {
  world::Chunk original;
  original.biomes[0] = 4;
  original.sections[3] = std::make_unique<world::ChunkSection>();
  original.sections[3]->blocks[0] = 16;
  original.sections[3]->sky_light[2] = 15;

  world::Chunk copy = original.clone();
  ASSERT_NE(copy.sections[3], nullptr);
  EXPECT_NE(copy.sections[3].get(), original.sections[3].get());
  EXPECT_EQ(copy.biomes[0], 4);
  EXPECT_EQ(copy.sections[3]->blocks[0], 16);
  EXPECT_EQ(copy.sections[3]->sky_light[2], 15);

  copy.biomes[0] = 7;
  copy.sections[3]->blocks[0] = 99;
  EXPECT_EQ(original.biomes[0], 4);
  EXPECT_EQ(original.sections[3]->blocks[0], 16);
}

TEST(ChunkTest, ChunkPosEqualityAndHash) {
  const world::ChunkPos a{.x = -1, .z = 0};
  const world::ChunkPos b{.x = 0, .z = -1};
  const world::ChunkPos same_as_a{.x = -1, .z = 0};

  EXPECT_EQ(a, same_as_a);
  EXPECT_NE(a, b);
  EXPECT_EQ(world::ChunkPosHash{}(a), world::ChunkPosHash{}(same_as_a));

  std::unordered_set<world::ChunkPos, world::ChunkPosHash> set{a, b, same_as_a};
  EXPECT_EQ(set.size(), 2U);
}

TEST(ChunkTest, SerializeDeserializeRoundTrip) {
  world::Chunk original;
  original.biomes[42] = 5;
  original.sections[0] = std::make_unique<world::ChunkSection>();
  original.sections[0]->blocks[0] = 16;
  original.sections[0]->blocks[world::SECTION_BLOCK_COUNT - 1] = 0xFFFF;
  original.sections[0]->block_light[0] = 0x05;
  original.sections[0]->sky_light[1] = 0x0F;

  const auto bytes = world::serialize_chunk(original);
  const auto decoded = world::deserialize_chunk(bytes);
  ASSERT_TRUE(decoded.has_value());

  EXPECT_EQ(decoded->biomes, original.biomes);
  ASSERT_NE(decoded->sections[0], nullptr);
  EXPECT_EQ(decoded->sections[0]->blocks, original.sections[0]->blocks);
  EXPECT_EQ(decoded->sections[0]->block_light, original.sections[0]->block_light);
  EXPECT_EQ(decoded->sections[0]->sky_light, original.sections[0]->sky_light);
  EXPECT_EQ(decoded->sections[1], nullptr);
}

TEST(ChunkTest, DeserializeRejectsInvalidData) {
  EXPECT_FALSE(world::deserialize_chunk({}).has_value());

  world::Chunk chunk;
  const auto valid = world::serialize_chunk(chunk);

  auto bad_version = valid;
  bad_version[0] = world::VERSION + 1;
  EXPECT_FALSE(world::deserialize_chunk(bad_version).has_value());

  auto bad_compression = valid;
  bad_compression[1] = 1;
  EXPECT_FALSE(world::deserialize_chunk(bad_compression).has_value());

  EXPECT_FALSE(world::deserialize_chunk(std::span<const uint8_t>(valid.data(), valid.size() - 10)).has_value());
}
