#include "protocol/byte_reader.hpp"
#include "protocol/constants.hpp"
#include "world/chunk.hpp"
#include "world/world.hpp"

#include <gtest/gtest.h>
#include <memory>

TEST(WorldEncodeTest, EmptyChunkWritesOnlyBiomes) {
  world::Chunk chunk;
  chunk.biomes.fill(4);

  auto encoded = world::World::encode_chunk(chunk);
  EXPECT_EQ(encoded.sections_mask, 0);
  ASSERT_EQ(encoded.data.size(), chunk.biomes.size());
  EXPECT_EQ(encoded.data[0], 4);
  EXPECT_EQ(encoded.data[255], 4);
}

TEST(WorldEncodeTest, SetsSectionMaskBitsForPresentSections) {
  world::Chunk chunk;
  chunk.sections[0] = std::make_unique<world::ChunkSection>();
  chunk.sections[3] = std::make_unique<world::ChunkSection>();

  auto encoded = world::World::encode_chunk(chunk);
  EXPECT_EQ(encoded.sections_mask, (1 << 0) | (1 << 3));
}

TEST(WorldEncodeTest, EncodesSectionHeaderBlocksAndLight) {
  world::Chunk chunk;
  chunk.biomes.fill(7);

  auto section = std::make_unique<world::ChunkSection>();
  section->blocks[0] = 0x10; // stone
  section->block_light[0] = 0x05;
  section->block_light[1] = 0x0A;
  section->sky_light[0] = 0x0F;
  section->sky_light[1] = 0x03;
  chunk.sections[0] = std::move(section);

  auto encoded = world::World::encode_chunk(chunk);
  EXPECT_EQ(encoded.sections_mask, 1);

  ByteReader reader(encoded.data);
  EXPECT_EQ(reader.read_byte(), protocol::BITS_PER_BLOCK);
  EXPECT_EQ(reader.read_varint(), 0);
  EXPECT_EQ(reader.read_varint(), 832);

  uint64_t first_word = static_cast<uint64_t>(reader.read_long());
  EXPECT_EQ(first_word & ((1ULL << protocol::BITS_PER_BLOCK) - 1), 0x10ULL);

  reader.skip(831 * 8);

  EXPECT_EQ(reader.read_byte(), 0xA5);
  reader.skip(2047);

  EXPECT_EQ(reader.read_byte(), 0x3F);
  reader.skip(2047);

  EXPECT_EQ(reader.remaining(), 256U);
  EXPECT_EQ(reader.read_byte(), 7);
}
