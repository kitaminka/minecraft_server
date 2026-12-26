#pragma once

#include "io/epoll.hpp"
#include "io/event_fd.hpp"
#include "world/chunk.hpp"
#include "world/chunk_storage.hpp"

#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace world {
class World {
public:
  World(std::filesystem::path regions_dir, Epoll& epoll, std::function<void(ChunkPos)> on_chunk_ready);
  ~World();

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  const Chunk* get_loaded_chunk(ChunkPos pos) const;
  void request_chunk(ChunkPos pos);
  bool set_block(BlockPos pos, uint16_t block_state);
  void save_chunk(ChunkPos pos);
  void save_all();
  static EncodedChunk encode_chunk(const Chunk& chunk);

private:
  struct LoadTask {
    ChunkPos pos;
  };

  struct SaveTask {
    ChunkPos pos;
    Chunk chunk;
  };

  using Task = std::variant<LoadTask, SaveTask>;

  struct CompletedChunk {
    ChunkPos pos;
    Chunk chunk;
  };

  ChunkStorage storage;
  std::unordered_map<ChunkPos, Chunk, ChunkPosHash> loaded_chunks;
  std::unordered_set<ChunkPos, ChunkPosHash> pending_chunks;
  std::function<void(ChunkPos)> on_chunk_ready;

  std::mutex queue_mutex;
  std::condition_variable queue_cv;
  std::deque<Task> task_queue;
  bool stopping{false};

  std::mutex completed_mutex;
  std::vector<CompletedChunk> completed_chunks;

  EventFd event_fd;
  std::thread worker;

  void worker_loop();
  void process_completed_chunks();
  static Chunk generate_chunk(int chunk_x, int chunk_z);
};
}
