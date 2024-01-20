// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/hash.h"

#include <farmhash.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace cobalt::util {
namespace {

constexpr uint32_t kBytesPerInt64 = 8;
constexpr uint32_t kSingleByteMask = 0xFF;

char GetByte(const uint64_t value, const size_t idx) {
  return static_cast<char>(value >> (kBytesPerInt64 * idx) & kSingleByteMask);
}

std::string LittleEndianBytes(const std::initializer_list<uint64_t> values) {
  std::string bytes(kBytesPerInt64 * values.size(), '\0');
  size_t vi = 0;
  for (const uint64_t value : values) {
    bytes[vi + 0] = GetByte(value, 0);
    bytes[vi + 1] = GetByte(value, 1);
    bytes[vi + 2] = GetByte(value, 2);
    bytes[vi + 3] = GetByte(value, 3);
    bytes[vi + 4] = GetByte(value, 4);
    bytes[vi + 5] = GetByte(value, 5);
    bytes[vi + 6] = GetByte(value, 6);
    bytes[vi + 7] = GetByte(value, 7);
    vi += kBytesPerInt64;
  }
  return bytes;
}

}  // namespace

std::string FarmhashFingerprint(const std::string &data) {
  const farmhash::uint128_t fingerprint = farmhash::Fingerprint128(data);
  return LittleEndianBytes({
      farmhash::Uint128Low64(fingerprint),
      farmhash::Uint128High64(fingerprint),
  });
}

std::string FarmhashFingerprint64(const std::string &data) {
  return LittleEndianBytes({
      farmhash::Fingerprint64(data),
  });
}

uint64_t Farmhash64(const std::string &data) { return farmhash::Fingerprint64(data); }

}  // namespace cobalt::util
