#pragma once

#include "protocol/types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

class ByteReader {
public:
  ByteReader(std::span<const uint8_t> buffer);

  uint8_t read_byte();
  VarInt read_varint();
  int32_t read_int();
  int64_t read_long();
  double read_double();
  float read_float();
  bool read_bool();
  int16_t read_short();
  uint16_t read_unsigned_short();
  BlockPos read_position();
  std::string read_string(int max_length);
  std::span<const uint8_t> read_bytes(size_t count);

  size_t remaining();
  int get_pos();
  void skip(size_t count);

private:
  std::span<const uint8_t> buffer;

  int cursor_pos{0};

  uint64_t read_be(int byte_count);
};
