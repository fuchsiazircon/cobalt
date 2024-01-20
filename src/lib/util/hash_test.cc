// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/hash.h"

#include <gtest/gtest.h>

namespace cobalt::util {
namespace {

TEST(HashTest, FarmhashFingerprint128) {
  EXPECT_EQ(FarmhashFingerprint128("cobalt"),
            std::string({0xf1, 0xc1, 0xef, 0x24, 0x81, 0x79, 0xa1, 0x91, 0x02, 0x04, 0xdb, 0x03,
                         0xf9, 0x8f, 0x2c, 0xd7}));
}

TEST(HashTest, FarmhashFingerprint64) {
  EXPECT_EQ(FarmhashFingerprint64("cobalt"),
            std::string({0x8b, 0x46, 0x65, 0xd5, 0x07, 0x36, 0x74, 0x2e}));
}

}  // namespace
}  // namespace cobalt::util
