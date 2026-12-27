#include "world/world.hpp"
#include "logger/logger.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/constants.hpp"
#include "world/chunk.hpp"
#include "world/constants.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

using namespace world;

namespace {
constexpr uint16_t BLOCK_AIR = 0x00;
constexpr uint16_t BLOCK_STONE = 0x10; // Block ID 1, metadata 0
constexpr uint16_t BLOCK_GRASS = 0x20; // Block ID 2, metadata 0
constexpr uint16_t BLOCK_DIRT = 0x30;  // Block ID 3, metadata 0

constexpr int SURFACE_HEIGHT = 31;
constexpr int DIRT_DEPTH = 3;
}

World::World(std::filesystem::path regions_dir, Epoll& epoll, std::function<void(ChunkPos)> on_chunk_ready)
    : storage(std::move(regions_dir)), on_chunk_ready(std::move(on_chunk_ready)), event_fd(epoll, [this]() { process_completed_chunks(); }),
      worker([this]() { worker_loop(); }) {}

World::~World() {
  {
    std::lock_guard lock(queue_mutex);
    stopping = true;
  }
  queue_cv.notify_all();
  if (worker.joinable()) {
    worker.join();
  }
}

const Chunk* World::get_loaded_chunk(ChunkPos pos) const {
  if (auto it = loaded_chunks.find(pos); it != loaded_chunks.end()) {
    return &it->second;
  }
  return nullptr;
}

void World::request_chunk(ChunkPos pos) {
  if (loaded_chunks.contains(pos) || pending_chunks.contains(pos)) {
    return;
  }

  pending_chunks.insert(pos);
  {
    std::lock_guard lock(queue_mutex);
    task_queue.push_back(LoadTask{pos});
  }
  queue_cv.notify_one();
}

bool World::set_block(BlockPos pos, uint16_t block_state) {
  if (pos.y < 0 || pos.y >= MAX_HEIGHT) {
    return false;
  }

  ChunkPos chunk_pos{floor_div(pos.x, SECTION_SIZE), floor_div(pos.z, SECTION_SIZE)};
  auto it = loaded_chunks.find(chunk_pos);
  if (it == loaded_chunks.end()) {
    return false;
  }

  int section_y = pos.y / SECTION_SIZE;
  auto& section = it->second.sections[section_y];
  if (!section) {
    section = std::make_unique<ChunkSection>();
    section->sky_light.fill(0xF);
  }

  int lx = pos.x - chunk_pos.x * SECTION_SIZE;
  int ly = pos.y % SECTION_SIZE;
  int lz = pos.z - chunk_pos.z * SECTION_SIZE;
  int index = ly * SECTION_SIZE * SECTION_SIZE + lz * SECTION_SIZE + lx;
  section->blocks[index] = block_state;

  save_chunk(chunk_pos);
  return true;
}

void World::save_chunk(ChunkPos pos) {
  if (auto it = loaded_chunks.find(pos); it != loaded_chunks.end()) {
    {
      std::lock_guard lock(queue_mutex);
      task_queue.push_back(SaveTask{pos, it->second.clone()});
    }
    queue_cv.notify_one();
  }
}

void World::save_all() {
  {
    std::lock_guard lock(queue_mutex);
    for (const auto& [pos, chunk] : loaded_chunks) {
      task_queue.push_back(SaveTask{pos, chunk.clone()});
    }
  }
  queue_cv.notify_one();
}

void World::worker_loop() {
  while (true) {
    Task task;
    {
      std::unique_lock lock(queue_mutex);
      queue_cv.wait(lock, [this]() { return stopping || !task_queue.empty(); });
      if (stopping && task_queue.empty()) {
        return;
      }
      task = std::move(task_queue.front());
      task_queue.pop_front();
    }

    if (auto* load_task = std::get_if<LoadTask>(&task)) {
      Chunk chunk = [&]() {
        if (std::optional<Chunk> loaded = storage.load(load_task->pos)) {
          return std::move(*loaded);
        }
        Chunk generated = generate_chunk();
        storage.save(load_task->pos, generated);
        return generated;
      }();

      {
        std::lock_guard lock(completed_mutex);
        completed_chunks.push_back({load_task->pos, std::move(chunk)});
      }
      event_fd.notify();
    } else if (auto* save_task = std::get_if<SaveTask>(&task)) {
      storage.save(save_task->pos, save_task->chunk);
    }
  }
}

void World::process_completed_chunks() {
  std::vector<CompletedChunk> ready;
  {
    std::lock_guard lock(completed_mutex);
    ready.swap(completed_chunks);
  }

  for (auto& item : ready) {
    pending_chunks.erase(item.pos);
    loaded_chunks.emplace(item.pos, std::move(item.chunk));
    if (on_chunk_ready) {
      on_chunk_ready(item.pos);
    }
  }
}

Chunk World::generate_chunk() {
  Chunk chunk;

  constexpr int GENERATED_SECTIONS = 3;
  for (int section_y = 0; section_y < GENERATED_SECTIONS; section_y++) {
    chunk.sections[section_y] = std::make_unique<ChunkSection>();
    ChunkSection& section = *chunk.sections[section_y];
    const int section_base_y = section_y * SECTION_SIZE;

    for (int ly = 0; ly < SECTION_SIZE; ly++) {
      const int y = section_base_y + ly;
      const int layer_start = ly * SECTION_SIZE * SECTION_SIZE;
      const int layer_end = layer_start + SECTION_SIZE * SECTION_SIZE;

      if (y > SURFACE_HEIGHT) {
        std::fill(section.blocks.begin() + layer_start, section.blocks.begin() + layer_end, BLOCK_AIR);
        std::fill(section.sky_light.begin() + layer_start, section.sky_light.begin() + layer_end, 0xF);
      } else if (y == SURFACE_HEIGHT) {
        std::fill(section.blocks.begin() + layer_start, section.blocks.begin() + layer_end, BLOCK_GRASS);
      } else if (y >= SURFACE_HEIGHT - DIRT_DEPTH) {
        std::fill(section.blocks.begin() + layer_start, section.blocks.begin() + layer_end, BLOCK_DIRT);
      } else {
        std::fill(section.blocks.begin() + layer_start, section.blocks.begin() + layer_end, BLOCK_STONE);
      }
    }
  }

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
