// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
#include "src/local_aggregation/aggregation_utils.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

using logger::kInvalidArguments;
using logger::kOK;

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

/*************************************GetUpdatedAggregate*****************************************/

/*** SUM tests ***/

TEST(AggregationUtilsTest, GetUpdatedAggregateSUMNoPriorValue) {
  const int64_t kStoredAggregate = 0;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::SUM, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

// Check that the function ignores the stored_aggregate argument if it is non-zero.
TEST(AggregationUtilsTest, GetUpdatedAggregateSUMWithBadPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::SUM, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

TEST(AggregationUtilsTest, GetUpdatedAggregateSUMWithPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::SUM, true, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue + kStoredAggregate, update_value);
}

/*** MAX tests ***/

TEST(AggregationUtilsTest, GetUpdatedAggregateMAXNoPriorValue) {
  const int64_t kStoredAggregate = 0;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MAX, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

// Check that the function ignores the stored_aggregate argument if it is non-zero.
TEST(AggregationUtilsTest, GetUpdatedAggregateMAXWithBadPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MAX, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

// Check that the function does not update the aggregate if it is larger than the new value.
TEST(AggregationUtilsTest, GetUpdatedAggregateMAXWithLargerPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MAX, true, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kStoredAggregate, update_value);
}

// Check that the function updates the aggregate if it is smaller than the new value.
TEST(AggregationUtilsTest, GetUpdatedAggregateMAXWithSmallerPriorValue) {
  const int64_t kStoredAggregate = 2;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MAX, true, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

/*** MIN tests ***/

TEST(AggregationUtilsTest, GetUpdatedAggregateMINNoPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MIN, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

// Check that the function ignores the stored_aggregate argument if it is non-zero.
TEST(AggregationUtilsTest, GetUpdatedAggregateMINWithBadPriorValue) {
  const int64_t kStoredAggregate = 2;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MIN, false, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

// Check that the function does not update the aggregate if it is smaller than the new value.
TEST(AggregationUtilsTest, GetUpdatedAggregateMINWithSmallerPriorValue) {
  const int64_t kStoredAggregate = 2;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MIN, true, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kStoredAggregate, update_value);
}

// Check that the function updates the aggregate if it is larger than the new value.
TEST(AggregationUtilsTest, GetUpdatedAggregateMINWithLargerPriorValue) {
  const int64_t kStoredAggregate = 45;
  const int64_t kNewValue = 4;
  auto [status, update_value] =
      GetUpdatedAggregate(ReportDefinition::MIN, true, kStoredAggregate, kNewValue);

  EXPECT_EQ(kOK, status);
  EXPECT_EQ(kNewValue, update_value);
}

}  // namespace cobalt::local_aggregation
