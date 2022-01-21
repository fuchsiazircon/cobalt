// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "src/lib/util/datetime_util.h"
#include "src/lib/util/hash.h"
#include "src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1_1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1_1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"

namespace cobalt::local_aggregation {

using ::testing::Contains;

class AtLeastOnceStringAggregationProcedureTest : public testing::TestAggregationProcedure {
 protected:
  void AddStringEventsForDay(uint32_t day_index, uint32_t num_event_codes,
                             const std::vector<std::string>& strings,
                             AggregationProcedure* procedure, ReportAggregate* aggregate) {
    std::unique_ptr<logger::EventRecord> record =
        MakeEventRecord(util::TimeInfo::FromDayIndex(day_index));

    StringEvent* event = record->event()->mutable_string_event();
    event->add_event_code(0);

    for (int i = 0; i < num_event_codes; i++) {
      event->set_event_code(0, i);
      for (const std::string& str : strings) {
        event->set_string_value(str);
        procedure->UpdateAggregate(*record, aggregate);
      }
    }
  }
};

TEST_F(AtLeastOnceStringAggregationProcedureTest, UpdateAggregate1DayReport) {
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(
      kStringMetricMetricId, kStringMetricUniqueDeviceStringCountsReport1DayReportIndex);

  ReportAggregate report_aggregate;
  const uint32_t kDayIndex = 10000;
  const uint32_t kNumEventCodes = 100;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
      "Aenean feugiat consectetur vestibulum.",
      "Integer a ullamcorper dolor.",
      "Praesent vel nulla quis metus consectetur aliquam sed ut felis.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, procedure.get(),
                        &report_aggregate);

  ASSERT_EQ(report_aggregate.daily().by_day_index().at(kDayIndex).string_hashes_size(),
            kTestStrings.size());

  for (uint32_t i = 0; i < kNumEventCodes; i++) {
    ASSERT_TRUE(report_aggregate.daily().by_day_index().contains(kDayIndex));
    ASSERT_EQ(report_aggregate.daily().by_day_index().at(kDayIndex).by_event_code(i).event_codes(0),
              i);
    ASSERT_EQ(report_aggregate.daily()
                  .by_day_index()
                  .at(kDayIndex)
                  .by_event_code(i)
                  .data()
                  .unique_strings()
                  .unique_strings()
                  .size(),
              kTestStrings.size());
  }
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, GenerateObservation1DayReport) {
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(
      kStringMetricMetricId, kStringMetricUniqueDeviceStringCountsReport1DayReportIndex);

  const uint32_t kDayIndex = 10000;
  util::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 10;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
      "Aenean feugiat consectetur vestibulum.",
      "Integer a ullamcorper dolor.",
      "Praesent vel nulla quis metus consectetur aliquam sed ut felis.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, procedure.get(),
                        &report_aggregate);

  lib::statusor::StatusOr<std::unique_ptr<Observation>> status_or_observation =
      GenerateObservation(time_info, procedure.get(), &report_aggregate);
  ASSERT_TRUE(status_or_observation.ok());
  std::unique_ptr<Observation> observation = status_or_observation.ConsumeValueOrDie();

  ASSERT_TRUE(observation);
  ASSERT_EQ(observation->string_histogram().string_histograms_size(), kNumEventCodes);

  const StringHistogramObservation& histogram = observation->string_histogram();

  std::vector<std::string> expected_hashes;
  expected_hashes.reserve(kTestStrings.size());
  for (const std::string& string : kTestStrings) {
    expected_hashes.push_back(util::FarmhashFingerprint(string));
  }

  for (const IndexHistogram& value : histogram.string_histograms()) {
    for (int i = 0; i < value.bucket_indices_size(); i++) {
      ASSERT_EQ(value.bucket_counts(i), 1);

      ASSERT_THAT(expected_hashes, Contains(histogram.string_hashes(value.bucket_indices(i))));
    }
  }

  // Check that obsolete aggregates get cleaned up.
  //  procedure->ObservationsCommitted(&report_aggregate, time_info);
  ObservationsCommitted(time_info, procedure.get(), &report_aggregate);
  ASSERT_EQ(report_aggregate.daily().by_day_index_size(), 0);
  EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(kDayIndex));

  // Check that calling observation generation the next day generates no observation.
  time_info.day_index++;
  status_or_observation = GenerateObservation(time_info, procedure.get(), &report_aggregate);
  ASSERT_EQ(status_or_observation.status().error_code(), StatusCode::OK);
  EXPECT_EQ(status_or_observation.ValueOrDie(), nullptr);
}

}  // namespace cobalt::local_aggregation
