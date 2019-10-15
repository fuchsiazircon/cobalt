// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
#include "src/local_aggregation/aggregation_utils.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AggregationUtilsTest, MakeDayWindow) {
  const int kNumDays = 7;
  auto window = MakeDayWindow(kNumDays);
  ASSERT_EQ(OnDeviceAggregationWindow::kDays, window.units_case());
  EXPECT_EQ(kNumDays, window.days());
}

TEST(AggregationUtilsTest, MakeHourWindow) {
  const int kNumHours = 1;
  auto window = MakeHourWindow(kNumHours);
  ASSERT_EQ(OnDeviceAggregationWindow::kHours, window.units_case());
  EXPECT_EQ(kNumHours, window.hours());
}

}  // namespace cobalt::local_aggregation
