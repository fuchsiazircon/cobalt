// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/numeric_stat_aggregation_procedure.h"

#include <limits>
#include <memory>

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/observation.pb.h"
#include "src/registry/packed_event_codes.h"
#include "src/registry/report_definition.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

using TimeInfo = AggregationProcedure::TimeInfo;

class NumericStatAggregationProcedureTest
    : public testing::TestAggregationProcedure,
      public ::testing::WithParamInterface<
          std::tuple<std::string, int64_t, std::vector<int64_t>, int64_t>> {
 public:
  void LogIntegerSequence(const std::vector<int64_t> &values,
                          AggregationProcedure::TimeInfo time_info, AggregationProcedure *procedure,
                          ReportAggregate *aggregate) {
    logger::EventRecord record = MakeEventRecord(time_info);
    IntegerEvent *event = record.event()->mutable_integer_event();
    for (int64_t value : values) {
      event->set_value(value);
      procedure->UpdateAggregate(record, aggregate);
    }
  }
};

namespace {

struct TestCase {
  std::string name;
  std::vector<int64_t> sequence;

  int64_t sum;
  int64_t min;
  int64_t max;
  int64_t mean;
  int64_t median;
  int64_t percentile_99;
};

::testing::internal::ParamGenerator<NumericStatAggregationProcedureTest::ParamType> MakeSuite(
    const std::vector<TestCase> &test_cases) {
  std::vector<NumericStatAggregationProcedureTest::ParamType> cases;
  for (const auto &test_case : test_cases) {
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7DaySumReportIndex,
        test_case.sequence, test_case.sum));
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7DayMinReportIndex,
        test_case.sequence, test_case.min));
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7DayMaxReportIndex,
        test_case.sequence, test_case.max));
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7DayMeanReportIndex,
        test_case.sequence, test_case.mean));
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7DayMedianReportIndex,
        test_case.sequence, test_case.median));
    cases.emplace_back(std::make_tuple(
        test_case.name, kIntegerMetricUniqueDeviceNumericStatsReport7Day99thPercentileReportIndex,
        test_case.sequence, test_case.percentile_99));
  }
  return ::testing::ValuesIn(cases);
}

std::string TestName(
    const ::testing::TestParamInfo<NumericStatAggregationProcedureTest::ParamType> &info) {
  std::string name = std::get<0>(info.param) + "_";
  switch (std::get<1>(info.param)) {
    case kIntegerMetricUniqueDeviceNumericStatsReport7DaySumReportIndex:
      name += "Sum";
      break;
    case kIntegerMetricUniqueDeviceNumericStatsReport7DayMinReportIndex:
      name += "Min";
      break;
    case kIntegerMetricUniqueDeviceNumericStatsReport7DayMaxReportIndex:
      name += "Max";
      break;
    case kIntegerMetricUniqueDeviceNumericStatsReport7DayMeanReportIndex:
      name += "Mean";
      break;
    case kIntegerMetricUniqueDeviceNumericStatsReport7DayMedianReportIndex:
      name += "Median";
      break;
    case kIntegerMetricUniqueDeviceNumericStatsReport7Day99thPercentileReportIndex:
      name += "99th_Percentile";
      break;
  }
  return name;
};

}  // namespace

TEST_P(NumericStatAggregationProcedureTest, GenerateObservations) {
  auto [_, report_type, integer_sequence, expected_value] = GetParam();

  uint32_t metric_id = kIntegerMetricMetricId;
  auto procedure = GetProcedureFor(metric_id, report_type);

  ReportAggregate report_aggregate;
  const uint32_t kDayIndex = 10;

  for (uint32_t day = 0; day <= kDayIndex; day++) {
    LogIntegerSequence(integer_sequence, TimeInfo::FromDayIndex(day), procedure.get(),
                       &report_aggregate);
  }

  auto status_or_observation = GenerateObservation(
      AggregationProcedure::TimeInfo::FromDayIndex(kDayIndex), procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  auto observation = std::move(status_or_observation.ValueOrDie());

  auto *obs = observation.get();
  ASSERT_TRUE(obs->has_integer());
  const auto &integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), 1);

  // (1 + 2 + 3 + 4) * 7 days
  ASSERT_EQ(integer_obs.values(0).value(), expected_value);

  // Check that obsolete aggregates were cleaned up.
  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex - 6), 0u);
}

INSTANTIATE_TEST_SUITE_P(Parameterized, NumericStatAggregationProcedureTest,
                         MakeSuite({
                             {.name = "Increasing",
                              .sequence = {1, 2, 3, 4},
                              .sum = 70,
                              .min = 1,
                              .max = 4,
                              .mean = 2,
                              .median = 2,
                              .percentile_99 = 4},
                             {.name = "Negative",
                              .sequence = {-1, -2, -3, -4},
                              .sum = -70,
                              .min = -4,
                              .max = -1,
                              .mean = -2,
                              .median = -2,
                              .percentile_99 = -1},
                             {.name = "Net_Zero",
                              .sequence = {-1, 0, 1},
                              .sum = 0,
                              .min = -1,
                              .max = 1,
                              .mean = 0,
                              .median = 0,
                              .percentile_99 = 1},
                         }),
                         TestName);

}  // namespace cobalt::local_aggregation
