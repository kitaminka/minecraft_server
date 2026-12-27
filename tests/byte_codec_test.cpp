#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

#include <algorithm>
#include <cstdint>
#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

TEST(ByteCodecTest, VarIntRoundTrip) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  const int32_t values[] = {0, 1, 127, 128, 300, 2147483647, -1, -2147483648};
  for (int32_t v : values) {
    writer.write_varint(v);
  }

  ByteReader reader(buffer);
  for (int32_t expected : values) {
    EXPECT_EQ(reader.read_varint(), expected);
  }
  EXPECT_EQ(reader.remaining(), 0U);
}

TEST(ByteCodecTest, PrimitivesAndStringRoundTrip) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  writer.write_bool(true);
  writer.write_byte(0xAB);
  writer.write_short(-12345);
  writer.write_int(0x12345678);
  writer.write_long(-9876543210123456LL);
  writer.write_float(3.5F);
  writer.write_double(-42.125);
  writer.write_string("minecraft");

  ByteReader reader(buffer);
  EXPECT_TRUE(reader.read_bool());
  EXPECT_EQ(reader.read_byte(), 0xAB);
  EXPECT_EQ(reader.read_short(), -12345);
  EXPECT_EQ(reader.read_int(), 0x12345678);
  EXPECT_EQ(reader.read_long(), -9876543210123456LL);
  EXPECT_FLOAT_EQ(reader.read_float(), 3.5F);
  EXPECT_DOUBLE_EQ(reader.read_double(), -42.125);
  EXPECT_EQ(reader.read_string(32), "minecraft");
  EXPECT_EQ(reader.remaining(), 0U);
}

TEST(ByteCodecTest, BlockPosRoundTrip) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  const BlockPos pos{.x = -1234, .y = 64, .z = 5678};
  writer.write_position(pos);

  ByteReader reader(buffer);
  const BlockPos decoded = reader.read_position();
  EXPECT_EQ(decoded.x, pos.x);
  EXPECT_EQ(decoded.y, pos.y);
  EXPECT_EQ(decoded.z, pos.z);
  EXPECT_EQ(reader.remaining(), 0U);
}

TEST(ByteCodecTest, ThrowsOnOutOfBoundsRead) {
  const std::vector<uint8_t> empty;
  ByteReader reader(empty);
  EXPECT_THROW(reader.read_byte(), std::runtime_error);
}

TEST(ByteCodecTest, UnsignedShortAndBytesRoundTrip) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  writer.write_short(static_cast<int16_t>(0xFFFF));
  const std::vector<uint8_t> payload = {0x01, 0x02, 0xFE, 0xFF};
  writer.write_bytes(payload);

  ByteReader reader(buffer);
  EXPECT_EQ(reader.read_unsigned_short(), 0xFFFF);
  const auto read_payload = reader.read_bytes(payload.size());
  ASSERT_EQ(read_payload.size(), payload.size());
  EXPECT_TRUE(std::equal(read_payload.begin(), read_payload.end(), payload.begin()));
  EXPECT_EQ(reader.remaining(), 0U);
}

TEST(ByteCodecTest, WriteAngleEncodesToByte) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  writer.write_angle(0.0F);
  writer.write_angle(90.0F);
  writer.write_angle(180.0F);
  writer.write_angle(270.0F);
  writer.write_angle(360.0F);

  ASSERT_EQ(buffer.size(), 5U);
  EXPECT_EQ(buffer[0], 0);
  EXPECT_EQ(buffer[1], 64);
  EXPECT_EQ(buffer[2], 128);
  EXPECT_EQ(buffer[3], 192);
  EXPECT_EQ(buffer[4], 0);
}

TEST(ByteCodecTest, CursorHelpersTrackPosition) {
  const std::vector<uint8_t> buffer = {10, 20, 30, 40, 50};
  ByteReader reader(buffer);

  EXPECT_EQ(reader.get_pos(), 0);
  EXPECT_EQ(reader.remaining(), 5U);

  EXPECT_EQ(reader.read_byte(), 10);
  EXPECT_EQ(reader.get_pos(), 1);
  EXPECT_EQ(reader.remaining(), 4U);

  reader.skip(2);
  EXPECT_EQ(reader.get_pos(), 3);
  EXPECT_EQ(reader.remaining(), 2U);
  EXPECT_EQ(reader.read_byte(), 40);
}

TEST(ByteCodecTest, BlockPosExtremeValuesRoundTrip) {
  std::vector<uint8_t> buffer;
  ByteWriter writer(buffer);

  const BlockPos extremes[] = {
      {.x = -33554432, .y = -2048, .z = -33554432},
      {.x = 33554431, .y = 2047, .z = 33554431},
      {.x = 0, .y = 0, .z = 0},
  };

  for (const auto& pos : extremes) {
    writer.write_position(pos);
  }

  ByteReader reader(buffer);
  for (const auto& expected : extremes) {
    const BlockPos decoded = reader.read_position();
    EXPECT_EQ(decoded.x, expected.x);
    EXPECT_EQ(decoded.y, expected.y);
    EXPECT_EQ(decoded.z, expected.z);
  }
  EXPECT_EQ(reader.remaining(), 0U);
}

TEST(ByteCodecTest, ThrowsOnInvalidVarIntAndStringAndBytes) {
  // VarInt too long
  const std::vector<uint8_t> bad_varint = {0x80, 0x80, 0x80, 0x80, 0x80};
  ByteReader varint_reader(bad_varint);
  EXPECT_THROW(varint_reader.read_varint(), std::runtime_error);

  std::vector<uint8_t> str_buf;
  ByteWriter str_writer(str_buf);
  str_writer.write_string("hello");
  ByteReader str_reader(str_buf);
  EXPECT_THROW(str_reader.read_string(4), std::runtime_error);

  const std::vector<uint8_t> truncated_str = {0x05, 'h', 'i'};
  ByteReader truncated_str_reader(truncated_str);
  EXPECT_THROW(truncated_str_reader.read_string(10), std::runtime_error);

  const std::vector<uint8_t> short_buf = {1, 2};
  ByteReader bytes_reader(short_buf);
  EXPECT_THROW(bytes_reader.read_bytes(3), std::runtime_error);
}
