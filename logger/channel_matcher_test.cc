// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_matcher.h"

#include <vector>

#include "./gtest.h"

namespace cobalt {
namespace logger {

namespace {

class TestChannelMatcher : public ChannelMatcher, public ::testing::Test {
 protected:
  TestChannelMatcher() : cache_writes(0), metric_id(1) {}

  void WriteCache(const MetricDefinition* metric, bool value) override {
    cache_writes += 1;
    ChannelMatcher::WriteCache(metric, value);
  }

 public:
  int32_t cache_writes;

  MetricDefinition MakeMetric(std::string acceptable_channel) {
    return MakeMetric(std::vector<std::string>({
        acceptable_channel,
    }));
  }

  MetricDefinition MakeMetric(std::vector<std::string> acceptable_channels) {
    MetricDefinition metric;
    metric.set_id(metric_id++);
    metric.set_project_id(10);
    metric.set_customer_id(10);
    for (auto channel : acceptable_channels) {
      metric.mutable_meta_data()->add_acceptable_channels(channel);
    }
    return metric;
  }

 private:
  int32_t metric_id;
};

}  // namespace

TEST_F(TestChannelMatcher, TestMatcher) {
  auto metric =
      MakeMetric({"whole-channel", "prefix-*", "*-suffix", "*-infix-*"});

  EXPECT_TRUE(Matches(&metric, "whole-channel"));
  EXPECT_TRUE(Matches(&metric, "prefix-channel"));
  EXPECT_TRUE(Matches(&metric, "channel-with-a-suffix"));
  EXPECT_TRUE(Matches(&metric, "an-infix-channel"));

  EXPECT_EQ(cache_writes, 4);
}

TEST_F(TestChannelMatcher, TestCaching) {
  std::string channel = "the-channel";
  auto metric_full = MakeMetric("the-channel");
  auto metric_prefix = MakeMetric("the-*");
  auto metric_suffix = MakeMetric("*-channel");
  auto metric_infix = MakeMetric("*-cha*");

  EXPECT_EQ(cache_writes, 0);

  // Each new metric should generate a cache write
  EXPECT_TRUE(Matches(&metric_full, channel));
  EXPECT_EQ(cache_writes, 1);

  EXPECT_TRUE(Matches(&metric_prefix, channel));
  EXPECT_EQ(cache_writes, 2);

  EXPECT_TRUE(Matches(&metric_suffix, channel));
  EXPECT_EQ(cache_writes, 3);

  EXPECT_TRUE(Matches(&metric_infix, channel));
  EXPECT_EQ(cache_writes, 4);

  // Once a metric has been seen once, the result is cached.
  EXPECT_TRUE(Matches(&metric_full, channel));
  EXPECT_TRUE(Matches(&metric_prefix, channel));
  EXPECT_TRUE(Matches(&metric_suffix, channel));
  EXPECT_TRUE(Matches(&metric_infix, channel));
  EXPECT_EQ(cache_writes, 4);

  // This code expects that the acceptable channels list doesn't change.
  metric_full.mutable_meta_data()->clear_acceptable_channels();
  metric_full.mutable_meta_data()->add_acceptable_channels(
      "non-matching-channel");

  // So this should still return true.
  EXPECT_TRUE(Matches(&metric_full, channel));
  EXPECT_EQ(cache_writes, 4);

  // But the cache is still invalidated if the channel name changes.
  EXPECT_TRUE(Matches(&metric_full, "non-matching-channel"));
  EXPECT_FALSE(Matches(&metric_full, channel));
  EXPECT_EQ(cache_writes, 6);
}

}  // namespace logger
}  // namespace cobalt
