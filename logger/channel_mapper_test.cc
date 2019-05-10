// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_mapper.h"

#include <vector>

#include "./gtest.h"

namespace cobalt {
namespace logger {

TEST(ChannelMapper, TestMapper) {
  ChannelMapper mapper(
      {"debug-channel-1", "debug-channel-2", "debug-channel-3"});

  // Only debug channels should map to DEBUG.
  EXPECT_EQ(mapper.MapToReleaseStage("debug-channel-1"), ReleaseStage::DEBUG);
  EXPECT_EQ(mapper.MapToReleaseStage("debug-channel-2"), ReleaseStage::DEBUG);
  EXPECT_EQ(mapper.MapToReleaseStage("debug-channel-3"), ReleaseStage::DEBUG);

  // Anything else should map to GA.
  EXPECT_EQ(mapper.MapToReleaseStage(""), ReleaseStage::GA);
  EXPECT_EQ(mapper.MapToReleaseStage("<unknown>"), ReleaseStage::GA);
  EXPECT_EQ(mapper.MapToReleaseStage("<unset>"), ReleaseStage::GA);
  EXPECT_EQ(mapper.MapToReleaseStage("prod-main"), ReleaseStage::GA);
}

}  // namespace logger
}  // namespace cobalt
