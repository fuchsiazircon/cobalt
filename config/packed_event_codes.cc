// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/packed_event_codes.h"
namespace cobalt {
namespace config {

std::vector<uint32_t> UnpackEventCodes(uint64_t packed_event_codes) {
  std::vector<uint32_t> event_codes;
  for (int i = 0; i < 5; i++) {
    event_codes.push_back((packed_event_codes & (kEventCodeMask << (10 * i))) >>
                          (10 * i));
  }
  return event_codes;
}

}  // namespace config
}  // namespace cobalt
