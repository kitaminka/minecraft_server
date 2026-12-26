#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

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
