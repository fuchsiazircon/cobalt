// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
#include "src/local_aggregation/aggregation_utils.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AggregationUtilsTest, MakeDayWindow) {
  const int kSevenDays = 7;
  auto window = MakeDayWindow(kSevenDays);
  ASSERT_EQ(OnDeviceAggregationWindow::kDays, window.units_case());
  EXPECT_EQ(kSevenDays, window.days());
}

TEST(AggregationUtilsTest, MakeHourWindow) {
  const int kOneHour = 1;
  auto window = MakeHourWindow(kOneHour);
  ASSERT_EQ(OnDeviceAggregationWindow::kHours, window.units_case());
  EXPECT_EQ(kOneHour, window.hours());
}

TEST(AggregationUtilsTest, AggregationWindowLabel) {
  OnDeviceAggregationWindow window_1_day;
  window_1_day.set_days(cobalt::AggregationDays(1));
  OnDeviceAggregationWindow window_7_day;
  window_7_day.set_days(cobalt::AggregationDays(7));
  OnDeviceAggregationWindow window_30_day;
  window_30_day.set_days(cobalt::AggregationDays(30));
  OnDeviceAggregationWindow window_1_hour;
  window_1_hour.set_hours(cobalt::AggregationHours(1));
  OnDeviceAggregationWindow empty_window;
  EXPECT_EQ("1d", AggregationWindowLabel(window_1_day));
  EXPECT_EQ("7d", AggregationWindowLabel(window_7_day));
  EXPECT_EQ("30d", AggregationWindowLabel(window_30_day));
  EXPECT_EQ("1h", AggregationWindowLabel(window_1_hour));
  EXPECT_EQ("", AggregationWindowLabel(empty_window));
}

}  // namespace cobalt::local_aggregation
