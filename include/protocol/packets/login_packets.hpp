#pragma once

#include "protocol/byte_reader.hpp"
#include "protocol/byte_writer.hpp"
#include "protocol/types.hpp"

#include <string>

namespace serverbound {
struct LoginStart {
  static constexpr VarInt ID = 0x00;

  std::string username;

  static LoginStart read(ByteReader& reader) { return {.username = reader.read_string(16)}; }
};
}

namespace clientbound {
struct Disconnect {
  static constexpr VarInt ID = 0x00;

  std::string reason;

  void write(ByteWriter& writer) const { writer.write_string(reason); }
};

struct LoginSuccess {
  static constexpr VarInt ID = 0x02;

  std::string uuid;
  std::string username;

  void write(ByteWriter& writer) const {
    writer.write_string(uuid);
    writer.write_string(username);
  }
};
}
