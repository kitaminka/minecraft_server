#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "protocol/byte_reader.hpp"
#include "protocol/types.hpp"

ByteReader::ByteReader(std::span<const uint8_t> buffer) : buffer(buffer) {}

uint8_t ByteReader::read_byte() {
  if (size_t(cursor_pos) >= buffer.size()) {
    throw std::runtime_error("Trying to read outside buffer");
  }
  uint8_t value = buffer[cursor_pos];
  cursor_pos++;
  return value;
}

std::span<const uint8_t> ByteReader::read_bytes(size_t count) {
  if (size_t(cursor_pos) + count > buffer.size()) {
    throw std::runtime_error("Trying to read outside buffer");
  }
  auto view = buffer.subspan(cursor_pos, count);
  cursor_pos += static_cast<int>(count);
  return view;
}

int32_t ByteReader::read_varint() {
  VarInt value = 0;

  for (int i = 0; i < 5; i++) {
    uint8_t byte = read_byte();

    value |= static_cast<uint32_t>(byte & 0x7F) << (i * 7);

    if ((byte & 0x80) == 0) {
      return value;
    }
  }

  throw std::runtime_error("VarInt too long");
}

std::string ByteReader::read_string(int max_length) {
  VarInt length = read_varint();

  if (length < 0 || size_t(length) > remaining() || length > max_length) {
    throw std::runtime_error("Invalid string length");
  }

  std::string res(buffer.begin() + cursor_pos, buffer.begin() + cursor_pos + length);

  cursor_pos += length;

  return res;
}

// Big-endian read
uint64_t ByteReader::read_be(int byte_count) {
  uint64_t res = 0;
  for (int i = 0; i < byte_count; i++) {
    res = (res << 8) | read_byte();
  }
  return res;
}

int32_t ByteReader::read_int() { return static_cast<int32_t>(read_be(sizeof(int32_t))); }

int16_t ByteReader::read_short() { return static_cast<int16_t>(read_be(sizeof(int16_t))); }

uint16_t ByteReader::read_unsigned_short() { return static_cast<uint16_t>(read_be(sizeof(uint16_t))); }

BlockPos ByteReader::read_position() {
  int64_t val = read_long();
  return {.x = static_cast<int32_t>(val >> 38),
          .y = static_cast<int32_t>((val << 26) >> 52),
          .z = static_cast<int32_t>((val << 38) >> 38)};
}

int64_t ByteReader::read_long() { return static_cast<int64_t>(read_be(sizeof(int64_t))); }

float ByteReader::read_float() {
  uint32_t raw = static_cast<uint32_t>(read_be(sizeof(float)));
  return std::bit_cast<float>(raw);
}

double ByteReader::read_double() {
  uint64_t raw = static_cast<uint64_t>(read_be(sizeof(double)));
  return std::bit_cast<double>(raw);
}

bool ByteReader::read_bool() { return read_byte(); }

size_t ByteReader::remaining() { return buffer.size() - size_t(cursor_pos); }

int ByteReader::get_pos() { return cursor_pos; }

void ByteReader::skip(size_t count) { cursor_pos += count; }
