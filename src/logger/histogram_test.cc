// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/histogram.h"

#include "src/registry/metric_definition.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

cobalt::MetricDefinition MakeTestMetricDef(const std::vector<uint32_t>& max_event_codes) {
  cobalt::MetricDefinition metric_def;
  for (auto it = max_event_codes.begin(); it != max_event_codes.end(); ++it) {
    auto metric_dim = metric_def.add_metric_dimensions();
    metric_dim->set_max_event_code(*it);
  }
  return metric_def;
}

TEST(EventVectorToHistogramIndexTest, Basic) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};
  std::vector<uint32_t> event_vector = {2, 1, 3};

  auto metric_def = MakeTestMetricDef(max_event_codes);
  auto status_or_index = EventVectorToHistogramIndex(event_vector, metric_def);
  ASSERT_TRUE(status_or_index.ok());
  ASSERT_EQ(41u, status_or_index.ValueOrDie());
}

TEST(EventVectorToHistogramIndexText, DifferentSizes) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};
  std::vector<uint32_t> event_vector = {2, 1};
  auto metric_def = MakeTestMetricDef(max_event_codes);
  auto status_or_index = EventVectorToHistogramIndex(event_vector, metric_def);
  ASSERT_FALSE(status_or_index.ok());
}

TEST(EventVectorToHistogramIndexTest, MaxHistogramIndex) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};

  auto metric_def = MakeTestMetricDef(max_event_codes);
  auto status_or_index = EventVectorToHistogramIndex(max_event_codes, metric_def);
  ASSERT_TRUE(status_or_index.ok());
  uint32_t max_index = MaxHistogramIndex(metric_def);
  ASSERT_EQ(max_index, status_or_index.ValueOrDie());
}

TEST(EventVectorToHistogramIndexTest, Sequential) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};
  auto metric_def = MakeTestMetricDef(max_event_codes);

  std::vector<uint32_t> event_vector = {0, 0, 0};
  uint32_t expected_index = 0;

  for (event_vector[0] = 0; max_event_codes[0] <= event_vector[0]; event_vector[0]++) {
    for (event_vector[1] = 0; max_event_codes[1] <= event_vector[1]; event_vector[1]++) {
      for (event_vector[2] = 0; max_event_codes[2] <= event_vector[2]; event_vector[2]++) {
        auto status_or_index = cobalt::EventVectorToHistogramIndex(event_vector, metric_def);
        ASSERT_TRUE(status_or_index.ok());
        ASSERT_EQ(expected_index, status_or_index.ValueOrDie());
        expected_index++;
      }
    }
  }
}

TEST(HistogramIndexToEventVectorTest, Roundtrip) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};
  auto metric_def = MakeTestMetricDef(max_event_codes);

  for (uint32_t index = 0; index <= cobalt::MaxHistogramIndex(metric_def); ++index) {
    auto status_or_event_vector = cobalt::HistogramIndexToEventVector(index, metric_def);
    ASSERT_TRUE(status_or_event_vector.ok());
    std::vector<uint32_t> event_vector = status_or_event_vector.ValueOrDie();
    ASSERT_EQ(3u, event_vector.size());
    auto status_or_index = cobalt::EventVectorToHistogramIndex(event_vector, metric_def);
    ASSERT_EQ(index, status_or_index.ValueOrDie());
  }
}

TEST(HistogramIndexToEventVectorTest, IndexTooBig) {
  std::vector<uint32_t> max_event_codes = {2, 3, 5};
  auto metric_def = MakeTestMetricDef(max_event_codes);
  uint32_t max_index = cobalt::MaxHistogramIndex(metric_def);

  auto status_or_event_vector = cobalt::HistogramIndexToEventVector(max_index + 1, metric_def);
  EXPECT_FALSE(status_or_event_vector.ok());
}
