// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/numeric_stat_aggregation_procedure.h"

#include <memory>

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context.h"
#include "src/logger/project_context_factory.h"
#include "src/registry/packed_event_codes.h"
#include "src/registry/report_definition.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

// TODO(fxbug.dev/53769): Merge with TestAggregationProcedure.
class NumericStatAggregationProcedureTest : public testing::TestAggregationProcedure {};

TEST_F(NumericStatAggregationProcedureTest, GenerateObservationsSum) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7DaySumReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = 100;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    ASSERT_EQ(val.value(), kValue * val.event_codes(0) * 7);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

TEST_F(NumericStatAggregationProcedureTest, GenerateObservationsMin) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7DayMinReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = 100;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    ASSERT_EQ(val.value(), kValue);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

TEST_F(NumericStatAggregationProcedureTest, GenerateObservationsMax) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7DayMaxReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = -100;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    ASSERT_EQ(val.value(), kValue);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

TEST_F(NumericStatAggregationProcedureTest, GenerateObservationsMean) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7DayMeanReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = 10;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue * day, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    ASSERT_EQ(val.value(), (40 + 50 + 60 + 70 + 80 + 90 + 100) / 7);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

TEST_F(NumericStatAggregationProcedureTest, GenerateObservationsMedian) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7DayMedianReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = 15;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue * day, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    // 60, 75, 90, 105, 120, 135, 150
    //              ^
    ASSERT_EQ(val.value(), 105);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

TEST_F(NumericStatAggregationProcedureTest, GenerateObservations99thPercentile) {
  uint32_t metric_id = kIntegerMetricMetricId;
  uint32_t report_index = kIntegerMetricUniqueDeviceNumericStatsReport7Day99thPercentileReportIndex;
  auto procedure = GetProcedureFor(metric_id, report_index);

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 5;
  const int64_t kValue = 15;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = kDayIndex - 6; day <= kDayIndex; day++) {
    AddNumericStatEvents(kNumEventCodes, kValue * day, day, procedure.get(), &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

  std::set<uint32_t> obs_event_codes;
  for (const auto &val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LE(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    // 60, 75, 90, 105, 120, 135, 150
    //              ^
    ASSERT_EQ(val.value(), 150);
  }
  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}
}  // namespace cobalt::local_aggregation
