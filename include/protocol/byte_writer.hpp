#pragma once

#include "protocol/types.hpp"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

class ByteWriter {
public:
  ByteWriter(std::vector<uint8_t>& buffer);

  void write_varint(VarInt value);
  void write_byte(uint8_t value);
  void write_int(int32_t value);
  void write_bool(bool value);
  void write_string(std::string_view value);
  void write_short(int16_t value);
  void write_long(int64_t value);
  void write_float(float value);
  void write_double(double value);
  void write_angle(Angle value);
  void write_position(BlockPos pos);
  void write_bytes(std::span<const uint8_t> value);

private:
  std::vector<uint8_t>& buffer;

  void write_be(uint64_t value, int byte_count);
};
