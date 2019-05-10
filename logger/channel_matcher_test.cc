// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_matcher.h"

#include "./gtest.h"

namespace cobalt {
namespace logger {

namespace {

class TestChannelMatcher : public ChannelMatcher, public ::testing::Test {
 protected:
  TestChannelMatcher() : cache_writes(0) {}

  void WriteCache(const MetricDefinition* metric, bool value) override {
    cache_writes += 1;
    ChannelMatcher::WriteCache(metric, value);
  }

 public:
  int32_t cache_writes;
};

}  // namespace

TEST_F(TestChannelMatcher, TestMatcher) {
  MetricDefinition metric;
  metric.mutable_meta_data()->add_acceptable_channels("whole-channel");
  metric.mutable_meta_data()->add_acceptable_channels("prefix-*");
  metric.mutable_meta_data()->add_acceptable_channels("*-suffix");
  metric.mutable_meta_data()->add_acceptable_channels("*-infix-*");

  EXPECT_EQ(cache_writes, 0);

  EXPECT_TRUE(Matches(&metric, "whole-channel"));
  EXPECT_EQ(cache_writes, 1);
  EXPECT_TRUE(Matches(&metric, "whole-channel"));
  EXPECT_EQ(cache_writes, 1);

  EXPECT_TRUE(Matches(&metric, "prefix-channel"));
  EXPECT_EQ(cache_writes, 2);
  EXPECT_TRUE(Matches(&metric, "prefix-channel"));
  EXPECT_EQ(cache_writes, 2);

  EXPECT_TRUE(Matches(&metric, "channel-with-a-suffix"));
  EXPECT_EQ(cache_writes, 3);
  EXPECT_TRUE(Matches(&metric, "channel-with-a-suffix"));
  EXPECT_EQ(cache_writes, 3);

  EXPECT_TRUE(Matches(&metric, "an-infix-channel"));
  EXPECT_EQ(cache_writes, 4);
  EXPECT_TRUE(Matches(&metric, "an-infix-channel"));
  EXPECT_EQ(cache_writes, 4);
}

}  // namespace logger
}  // namespace cobalt
