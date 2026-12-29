#include "world/chunk.hpp"
#include "logger/logger.hpp"
#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "world/constants.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

using namespace world;

std::size_t ChunkPosHash::operator()(const ChunkPos& pos) const noexcept {
  // Casting int32_t -> uint32_t -> uint64_t to avoid overwriting unwanted bits when pos contains negative values
  uint64_t key = static_cast<uint64_t>(static_cast<uint32_t>(pos.x)) << 32 | static_cast<uint32_t>(pos.z);
  return std::hash<uint64_t>{}(key);
}

/*
Format:
  uint8_t version = 0
  uint8_t compression = 0
  uint16_t section_mask
  uint8_t biomes[256]
  for each set bit i in section_mask:
    uint16_t blocks[4096]
    uint8_t block_light[2048] // 2 per byte
    uint8_t sky_light[2048] // 2 per byte
*/
std::vector<uint8_t> world::serialize_chunk(const Chunk& chunk) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  writer.write_byte(VERSION);
  writer.write_byte(0); // Uncompressed

  uint16_t sections_mask = 0;

  std::vector<uint8_t> block_buffer;
  ByteWriter block_writer(block_buffer);

  for (std::size_t i = 0; i < chunk.sections.size(); i++) {
    auto& section = chunk.sections.at(i);
    if (section.get() == nullptr)
      continue;

    sections_mask |= 1 << i;

    for (auto block : section->blocks) {
      block_writer.write_short(block);
    }

    for (std::size_t j = 0; j < section->block_light.size(); j += 2) {
      block_writer.write_byte(section->block_light.at(j) | section->block_light.at(j + 1) << 4);
    }

    for (std::size_t j = 0; j < section->sky_light.size(); j += 2) {
      block_writer.write_byte(section->sky_light.at(j) | section->sky_light.at(j + 1) << 4);
    }
  }

  writer.write_short(sections_mask);

  writer.write_bytes(chunk.biomes);
  writer.write_bytes(block_buffer);

  return buffer;
}

std::optional<Chunk> world::deserialize_chunk(std::span<const uint8_t> data) {
  try {
    ByteReader reader(data);

    uint8_t version = reader.read_byte();
    if (version != VERSION)
      return std::nullopt;
    uint8_t compression = reader.read_byte();
    if (compression)
      return std::nullopt;

    uint16_t section_mask = reader.read_unsigned_short();

    Chunk chunk;

    std::span<const uint8_t> biomes = reader.read_bytes(chunk.biomes.size());
    std::copy(biomes.begin(), biomes.end(), chunk.biomes.begin());

    for (std::size_t i = 0; i < sizeof(section_mask) * 8; i++) {
      bool val = section_mask >> i & 0x1;

      if (val) {
        chunk.sections[i] = std::make_unique<ChunkSection>();
        ChunkSection* section = chunk.sections[i].get();
        auto& blocks = section->blocks;

        for (std::size_t j = 0; j < blocks.size(); j++) {
          blocks[j] = reader.read_unsigned_short();
        }

        auto& block_light = section->block_light;
        for (std::size_t j = 0; j < block_light.size(); j += 2) {
          uint8_t value = reader.read_byte();
          block_light[j] = value & 0xF;
          block_light[j + 1] = value >> 4 & 0xF;
        }

        auto& sky_light = section->sky_light;
        for (std::size_t j = 0; j < sky_light.size(); j += 2) {
          uint8_t value = reader.read_byte();
          sky_light[j] = value & 0xF;
          sky_light[j + 1] = value >> 4 & 0xF;
        }
      }
    }

    return chunk;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

Chunk Chunk::clone() const {
  Chunk copy;
  copy.biomes = biomes;
  for (std::size_t i = 0; i < sections.size(); i++) {
    if (sections[i]) {
      copy.sections[i] = std::make_unique<ChunkSection>(*sections[i]);
    }
  }
  return copy;
}
