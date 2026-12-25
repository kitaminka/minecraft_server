#pragma once

#include "protocol/types.hpp"
#include "world/constants.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace world {
struct ChunkSection {
  std::array<uint16_t, SECTION_BLOCK_COUNT> blocks{0};
  std::array<uint8_t, SECTION_BLOCK_COUNT> block_light{0};
  std::array<uint8_t, SECTION_BLOCK_COUNT> sky_light{0}; // Optional, only in overworld
};

struct Chunk {
  std::array<std::unique_ptr<ChunkSection>, SECTION_COUNT> sections;
  std::array<uint8_t, SECTION_BIOME_COUNT> biomes;

  Chunk() {
    biomes.fill(1); // Plains biome
  }

  Chunk clone() const;
};

struct EncodedChunk {
  VarInt sections_mask{0};
  std::vector<uint8_t> data;
};

struct ChunkPos {
  int32_t x{0};
  int32_t z{0};

  bool operator==(const ChunkPos& pos) const = default;
};

struct ChunkPosHash {
  std::size_t operator()(const ChunkPos& pos) const noexcept;
};

std::vector<uint8_t> serialize_chunk(const Chunk& chunk);
std::optional<Chunk> deserialize_chunk(std::span<const uint8_t> data);
}
