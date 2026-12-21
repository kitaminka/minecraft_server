#include "world/chunk_storage.hpp"
#include "logger/logger.hpp"
#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "world/constants.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <vector>

using namespace world;

namespace {
constexpr std::size_t CHUNK_LENGTH_PREFIX_SIZE = 4;

int floor_mod(int32_t value, int32_t divisor) {
  int32_t r = value % divisor;
  if (r < 0)
    r += divisor;
  return r;
}

std::size_t sectors_for_bytes(std::size_t bytes) { return (bytes + RegionFile::SECTOR_SIZE - 1) / RegionFile::SECTOR_SIZE; }
}

RegionFile::RegionFile(const std::filesystem::path& path) : path(path) {
  if (!std::filesystem::exists(path)) {
    std::ofstream out(path, std::ios::binary);
    std::vector<uint8_t> empty_header(HEADER_SIZE, 0);
    out.write(reinterpret_cast<const char*>(empty_header.data()), empty_header.size());
  }

  file.open(path, std::ios::binary | std::ios::in | std::ios::out);
  if (!file) {
    throw std::runtime_error(std::format("Failed to open region file: {}", path.string()));
  }

  read_header();
}

int RegionFile::to_index(int local_x, int local_z) { return local_x + local_z * REGION_WIDTH; }

void RegionFile::validate_local_coords(int local_x, int local_z) {
  if (local_x < 0 || local_x >= REGION_WIDTH || local_z < 0 || local_z >= REGION_WIDTH) {
    throw std::out_of_range(std::format("Local chunk coords out of range: ({}, {})", local_x, local_z));
  }
}

void RegionFile::read_header() {
  file.seekg(0, std::ios::end);
  std::size_t file_size = file.tellg();

  if (file_size < HEADER_SIZE) {
    std::vector<uint8_t> padding(HEADER_SIZE - file_size, 0);
    file.write(reinterpret_cast<const char*>(padding.data()), padding.size());
    file_size = HEADER_SIZE;
  }

  std::size_t total_sectors = std::max(HEADER_SECTORS, sectors_for_bytes(file_size));
  sector_used.assign(total_sectors, false);
  mark_sectors(0, HEADER_SECTORS, true);

  std::vector<uint8_t> header_buf(HEADER_SIZE, 0);
  file.seekg(0);
  file.read(reinterpret_cast<char*>(header_buf.data()), header_buf.size());

  ByteReader reader(header_buf);
  for (int i = 0; i < CHUNK_COUNT; i++) {
    Entry entry;
    entry.sector_offset = reader.read_int();
    entry.sector_count = reader.read_unsigned_short();
    entry.reserved = reader.read_unsigned_short();

    if (entry.sector_offset < HEADER_SECTORS || entry.sector_offset + entry.sector_count > total_sectors || entry.sector_count == 0) {
      entries[i] = {};
      continue;
    }

    entries[i] = entry;
    mark_sectors(entry.sector_offset, entry.sector_count, true);
  }
}

void RegionFile::write_entry(int index) {
  std::vector<uint8_t> buf;
  ByteWriter writer(buf);

  const Entry& entry = entries[index];
  writer.write_int(entry.sector_offset);
  writer.write_short(entry.sector_count);
  writer.write_short(entry.reserved);

  file.seekp(index * ENTRY_SIZE);
  file.write(reinterpret_cast<const char*>(buf.data()), buf.size());
}

void RegionFile::mark_sectors(uint32_t offset, uint16_t count, bool used) {
  std::size_t end = offset + count;
  if (used && end > sector_used.size()) {
    sector_used.resize(end, false);
  }
  for (std::size_t i = offset; i < std::min(end, sector_used.size()); i++) {
    sector_used[i] = used;
  }
}

uint32_t RegionFile::find_free_sector(uint16_t needed) {
  std::size_t run_start = HEADER_SECTORS;
  std::size_t run_length = 0;

  for (std::size_t i = HEADER_SECTORS; i < sector_used.size(); i++) {
    if (sector_used[i]) {
      run_length = 0;
      continue;
    }
    if (run_length == 0)
      run_start = i;
    if (++run_length == needed)
      return run_start;
  }

  return run_length > 0 ? run_start : sector_used.size();
}

std::optional<Chunk> RegionFile::load(int local_x, int local_z) {
  validate_local_coords(local_x, local_z);

  const Entry& entry = entries[to_index(local_x, local_z)];
  if (entry.sector_offset == 0 || entry.sector_count == 0) {
    return std::nullopt;
  }

  file.seekg(entry.sector_offset * SECTOR_SIZE);

  std::array<uint8_t, CHUNK_LENGTH_PREFIX_SIZE> length_buf{};
  file.read(reinterpret_cast<char*>(length_buf.data()), length_buf.size());

  ByteReader length_reader(length_buf);
  uint32_t data_length = length_reader.read_int();
  if (data_length == 0 || CHUNK_LENGTH_PREFIX_SIZE + data_length > entry.sector_count * SECTOR_SIZE) {
    logger::error("Invalid chunk length {} at ({}, {}) in {}", data_length, local_x, local_z, path.string());
    return std::nullopt;
  }

  std::vector<uint8_t> data(data_length);
  file.read(reinterpret_cast<char*>(data.data()), data.size());

  return deserialize_chunk(data);
}

void RegionFile::save(int local_x, int local_z, const Chunk& chunk) {
  validate_local_coords(local_x, local_z);

  std::vector<uint8_t> serialized = serialize_chunk(chunk);
  uint16_t needed_sectors = sectors_for_bytes(CHUNK_LENGTH_PREFIX_SIZE + serialized.size());

  int index = to_index(local_x, local_z);
  Entry old_entry = entries[index];

  bool reusing = old_entry.sector_offset != 0 && needed_sectors <= old_entry.sector_count;
  uint32_t target_offset = reusing ? old_entry.sector_offset : find_free_sector(needed_sectors);

  std::vector<uint8_t> sector_buf;
  sector_buf.reserve(needed_sectors * SECTOR_SIZE);
  ByteWriter writer(sector_buf);
  writer.write_int(serialized.size());
  writer.write_bytes(serialized);
  sector_buf.resize(needed_sectors * SECTOR_SIZE, 0);

  file.seekp(target_offset * SECTOR_SIZE);
  file.write(reinterpret_cast<const char*>(sector_buf.data()), sector_buf.size());

  entries[index] = {.sector_offset = target_offset, .sector_count = needed_sectors, .reserved = 0};
  write_entry(index);
  file.flush();

  if (reusing) {
    if (needed_sectors < old_entry.sector_count) {
      mark_sectors(old_entry.sector_offset + needed_sectors, old_entry.sector_count - needed_sectors, false);
    }
  } else {
    mark_sectors(target_offset, needed_sectors, true);
    if (old_entry.sector_offset != 0) {
      mark_sectors(old_entry.sector_offset, old_entry.sector_count, false);
    }
  }
}

ChunkStorage::ChunkStorage(std::filesystem::path regions_dir) : regions_dir(std::move(regions_dir)) {
  if (!this->regions_dir.empty()) {
    std::filesystem::create_directories(this->regions_dir);
  }
}

std::filesystem::path ChunkStorage::get_region_path(int32_t region_x, int32_t region_z) const {
  return regions_dir / std::format("r.{}.{}.mcr", region_x, region_z);
}

RegionFile& ChunkStorage::get_or_open_region(int32_t region_x, int32_t region_z) {
  ChunkPos key{region_x, region_z};
  if (auto it = open_regions.find(key); it != open_regions.end()) {
    return it->second;
  }

  auto [inserted, _] = open_regions.try_emplace(key, get_region_path(region_x, region_z));
  return inserted->second;
}

std::optional<Chunk> ChunkStorage::load(ChunkPos pos) {
  int32_t region_x = floor_div(pos.x, RegionFile::REGION_WIDTH);
  int32_t region_z = floor_div(pos.z, RegionFile::REGION_WIDTH);
  int local_x = floor_mod(pos.x, RegionFile::REGION_WIDTH);
  int local_z = floor_mod(pos.z, RegionFile::REGION_WIDTH);

  if (!open_regions.contains({region_x, region_z}) && !std::filesystem::exists(get_region_path(region_x, region_z))) {
    return std::nullopt;
  }

  return get_or_open_region(region_x, region_z).load(local_x, local_z);
}

void ChunkStorage::save(ChunkPos pos, const Chunk& chunk) {
  int32_t region_x = floor_div(pos.x, RegionFile::REGION_WIDTH);
  int32_t region_z = floor_div(pos.z, RegionFile::REGION_WIDTH);
  int local_x = floor_mod(pos.x, RegionFile::REGION_WIDTH);
  int local_z = floor_mod(pos.z, RegionFile::REGION_WIDTH);

  get_or_open_region(region_x, region_z).save(local_x, local_z, chunk);
}
