#include "world/world.hpp"
#include "logger/logger.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/constants.hpp"
#include "world/chunk.hpp"
#include "world/constants.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

using namespace world;

World::World(std::filesystem::path regions_dir) : storage(std::move(regions_dir)) {}

const Chunk& World::get_chunk(int chunk_x, int chunk_z) {
  ChunkPos pos{chunk_x, chunk_z};
  if (auto it = loaded_chunks.find(pos); it != loaded_chunks.end()) {
    return it->second;
  }

  std::optional<Chunk> loaded = storage.load(pos);
  if (loaded.has_value()) {
    auto [it, _] = loaded_chunks.emplace(pos, std::move(*loaded));
    return it->second;
  }

  Chunk generated = generate_chunk(chunk_x, chunk_z);
  storage.save(pos, generated);
  auto [it, _] = loaded_chunks.emplace(pos, std::move(generated));
  return it->second;
}

void World::save_chunk(ChunkPos pos) {
  if (auto it = loaded_chunks.find(pos); it != loaded_chunks.end()) {
    storage.save(pos, it->second);
  }
}

void World::save_all() {
  for (const auto& [pos, chunk] : loaded_chunks) {
    storage.save(pos, chunk);
  }
}

Chunk World::generate_chunk(int chunk_x, int chunk_z) {
  Chunk chunk;

  chunk.sections[0] = std::make_unique<ChunkSection>();
  chunk.sections[1] = std::make_unique<ChunkSection>();
  chunk.sections[2] = std::make_unique<ChunkSection>();

  chunk.sections[0]->blocks.fill(0x20); // Grass Block
  chunk.sections[1]->blocks.fill(0x20); // Grass Block
  chunk.sections[2]->sky_light.fill(0xF);
  chunk.sections[1]->sky_light.fill(0xF);

  return chunk;
}

EncodedChunk World::encode_chunk(const Chunk& chunk) {
  EncodedChunk encoded_chunk;
  ByteWriter writer(encoded_chunk.data);

  for (int i = 0; i < chunk.sections.size(); i++) {
    auto& section = chunk.sections.at(i);
    if (section.get() == nullptr)
      continue;

    encoded_chunk.sections_mask |= 1 << i;

    writer.write_byte(protocol::BITS_PER_BLOCK);
    writer.write_varint(0);

    std::vector<uint64_t> blocks(832, 0);

    for (int j = 0; j < section->blocks.size(); j++) {
      int num = j * protocol::BITS_PER_BLOCK;
      int index = num / 64;
      int offset = num % 64;
      int total_length = offset + protocol::BITS_PER_BLOCK;

      blocks[index] |= uint64_t(section->blocks.at(j)) << offset;

      if (total_length > 64) {
        blocks[index + 1] |= (section->blocks.at(j) >> (64 - offset));
      }
    }

    writer.write_varint(blocks.size());

    for (auto value : blocks) {
      writer.write_long(value);
    }

    for (std::size_t j = 0; j < section->block_light.size(); j += 2) {
      writer.write_byte(section->block_light.at(j) | section->block_light.at(j + 1) << 4);
    }

    for (std::size_t j = 0; j < section->sky_light.size(); j += 2) {
      writer.write_byte(section->sky_light.at(j) | section->sky_light.at(j + 1) << 4);
    }
  }

  writer.write_bytes(chunk.biomes);

  return encoded_chunk;
}
