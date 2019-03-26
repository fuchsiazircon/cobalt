// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_PACKED_EVENT_CODES_H_
#define COBALT_CONFIG_PACKED_EVENT_CODES_H_

#include <cstdint>
#include <iostream>
#include <vector>

namespace cobalt {
namespace config {

// This is the mask for pulling event codes out of packed event codes. It is
// equivalent to 0b1111111111
const uint64_t kEventCodeMask = 0x3FF;

std::vector<uint32_t> UnpackEventCodes(uint64_t packed_event_codes);

template <class Iterator>
uint64_t PackEventCodes(const Iterator& event_codes) {
  int i = 0;
  uint64_t packed_event_codes = 0;
  for (auto code : event_codes) {
    if (i < 5) {
      packed_event_codes |= (((uint64_t)code & kEventCodeMask) << (10 * i));
      i += 1;
    }
  }
  return packed_event_codes;
}

}  // namespace config
}  // namespace cobalt

#endif  // COBALT_CONFIG_PACKED_EVENT_CODES_H_
