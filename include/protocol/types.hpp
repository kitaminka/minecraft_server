#pragma once

#include <cstdint>
#include <array>
#include <string>

#include <openssl/md5.h>

using VarInt = int32_t;
using UUID = std::array<uint8_t, MD5_DIGEST_LENGTH>;

struct ListPlayer {
  UUID uuid;
  std::string name;
  VarInt prop_count{0};
  VarInt gamemode{0};
  VarInt ping{0};
  bool has_display_name{false};
};
