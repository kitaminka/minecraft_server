#pragma once

#include <cstdint>
#include <array>

#include <openssl/md5.h>

using VarInt = int32_t;
using UUID = std::array<uint8_t, MD5_DIGEST_LENGTH>;
