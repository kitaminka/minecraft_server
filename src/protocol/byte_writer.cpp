#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

#include <bit>
#include <cmath>
#include <cstdint>

ByteWriter::ByteWriter(std::vector<uint8_t>& buffer) : buffer(buffer) {}

void ByteWriter::write_varint(VarInt value) {
  auto uvalue = static_cast<uint32_t>(value);
  while ((uvalue & ~0x7F) != 0) {
    write_byte((uvalue & 0x7F) | 0x80);
    uvalue = uvalue >> 7;
  }
  write_byte(uvalue);
}

void ByteWriter::write_byte(uint8_t value) { buffer.push_back(value); }

void ByteWriter::write_string(std::string_view value) {
  write_varint(value.size());
  buffer.insert(buffer.end(), value.begin(), value.end());
}

void ByteWriter::write_bytes(std::span<const uint8_t> value) { buffer.insert(buffer.end(), value.begin(), value.end()); }

void ByteWriter::write_short(int16_t value) { write_be(std::bit_cast<uint16_t>(value), sizeof(value)); }

void ByteWriter::write_long(int64_t value) { write_be(std::bit_cast<uint64_t>(value), sizeof(value)); }

void ByteWriter::write_int(int32_t value) { write_be(std::bit_cast<uint32_t>(value), sizeof(value)); }

void ByteWriter::write_float(float value) { write_be(std::bit_cast<uint32_t>(value), sizeof(value)); }

void ByteWriter::write_double(double value) { write_be(std::bit_cast<uint64_t>(value), sizeof(value)); }

void ByteWriter::write_bool(bool value) { write_byte(value); }

void ByteWriter::write_angle(Angle value) {
  uint8_t angle = static_cast<uint8_t>(static_cast<int32_t>(std::floor(value * 256.0f / 360.0f)) & 0xFF);
  write_byte(angle);
}

void ByteWriter::write_position(BlockPos pos) {
  uint64_t encoded = ((static_cast<uint64_t>(pos.x) & 0x3FFFFFF) << 38) |
                     ((static_cast<uint64_t>(pos.y) & 0xFFF) << 26) |
                     (static_cast<uint64_t>(pos.z) & 0x3FFFFFF);
  write_long(static_cast<int64_t>(encoded));
}

// Big-endian write
void ByteWriter::write_be(uint64_t value, int byte_count) {
  for (int i = (byte_count - 1) * 8; i >= 0; i -= 8) {
    write_byte((value >> i) & 0xFF);
  }
}
