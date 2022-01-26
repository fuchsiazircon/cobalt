// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/aggregation_procedures/at_least_once_string_aggregation_procedure.h"

#include <memory>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "src/lib/util/datetime_util.h"
#include "src/lib/util/testing/test_with_files.h"
#include "src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1_1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1_1/testing/test_registry.cb.h"
#include "src/logger/project_context.h"
#include "src/logger/project_context_factory.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::local_aggregation {

class AtLeastOnceStringAggregationProcedureTest : public testing::TestAggregationProcedure {
 protected:
  void AddStringEventsForDay(uint32_t day_index, uint32_t num_event_codes,
                       const std::vector<std::string>& strings, AggregationProcedure* procedure,
                       ReportAggregate* aggregate) {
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

// TEST_F(AtLeastOnceAggregationProcedureTest, UpdateAggregate1DayReport) {
//   uint32_t metric_id = kOccurrenceMetricMetricId;
//   int report_index = kOccurrenceMetricUniqueDeviceCountsReport1DayReportIndex;

//   ReportDefinition report = GetReportDef(metric_id, report_index);
//   std::unique_ptr<AggregationProcedure> procedure = GetProcedure(metric_id, report_index);

//   const uint32_t kDayIndex = 10000;
//   uint32_t kNumEventCodes = 100;
//   ASSERT_GE(report.event_vector_buffer_max(), kNumEventCodes);

//   ReportAggregate aggregate;
//   AddOccurrenceEventsForDay(kNumEventCodes, kDayIndex, procedure.get(), &aggregate);

//   for (uint32_t i = 0; i < kNumEventCodes; ++i) {
//     ASSERT_TRUE(aggregate.daily().by_day_index().contains(kDayIndex));
//     ASSERT_EQ(aggregate.daily().by_day_index().at(kDayIndex).by_event_code(i).event_codes(0),
//               i + 1);
//     ASSERT_TRUE(aggregate.daily()
//                     .by_day_index()
//                     .at(kDayIndex)
//                     .by_event_code(i)
//                     .data()
//                     .at_least_once()
//                     .at_least_once());
//   }
// }

TEST_F(AtLeastOnceStringAggregationProcedureTest, UpdateAggregate1DayReport) {
  std::unique_ptr<AggregationProcedure> procedure =
      GetProcedureFor(
        kStringMetricMetricId, 
        kStringMetricUniqueDeviceStringCountsReport1DayReportIndex);

  ReportAggregate aggregate;
  const uint32_t kDayIndex = 10000;
  const uint32_t kNumEventCodes = 100;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
      "Aenean feugiat consectetur vestibulum.",
      "Integer a ullamcorper dolor.",
      "Praesent vel nulla quis metus consectetur aliquam sed ut felis.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, procedure.get(), &aggregate);

  // ASSERT_EQ(aggregate.hourly().by_hour_id_size(), 1);
  // ASSERT_EQ(aggregate.hourly().by_hour_id().at(kHourId).by_event_code_size(), kNumEventCodes);

  for (uint32_t i = 0; i < kNumEventCodes; i++) {
    ASSERT_TRUE(aggregate.daily().by_day_index().contains(kDayIndex));
    ASSERT_EQ(aggregate.daily().by_day_index().at(kDayIndex).by_event_code(i).event_codes(0),
              i + 1);
    // ASSERT_TRUE(aggregate.daily().by_day_index().at(kDayIndex).by_event_code(i).data())
  }
}

// TEST_F(AtLeastOnceAggregationProcedureTest, GenerateObservation1DayReport) {
//   uint32_t metric_id = kOccurrenceMetricMetricId;
//   int report_index = kOccurrenceMetricUniqueDeviceCountsReport1DayReportIndex;
//   std::unique_ptr<AggregationProcedure> procedure = GetProcedure(metric_id, report_index);

//   const uint32_t kDayIndex = 10000;
//   util::TimeInfo time_info;
//   time_info.day_index = kDayIndex;

//   const uint32_t kNumEventCodes = 100;
//   ASSERT_GE(GetReportDef(metric_id, report_index).event_vector_buffer_max(), kNumEventCodes);

//   ReportAggregate report_aggregate;
//   AddOccurrenceEventsForDay(kNumEventCodes, kDayIndex, procedure.get(), &report_aggregate);

//   lib::statusor::StatusOr<std::unique_ptr<Observation>> status_or_observation =
//       procedure->GenerateObservation(time_info, &report_aggregate);
//   ASSERT_TRUE(status_or_observation.ok());
//   std::unique_ptr<Observation> observation = std::move(status_or_observation.ValueOrDie());

//   ASSERT_TRUE(observation->has_integer());
//   const IntegerObservation &integer_obs = observation->integer();
//   ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);

//   std::set<uint32_t> obs_event_codes;
//   for (const IntegerObservation::Value &val : integer_obs.values()) {
//     ASSERT_EQ(val.event_codes_size(), 1);
//     uint32_t first = val.event_codes(0);
//     ASSERT_LE(first, kNumEventCodes);
//     obs_event_codes.insert(first);
//     ASSERT_EQ(val.value(), 1);
//   }
//   ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

//   // Check that obsolete aggregates get cleaned up.
//   procedure->ObservationsCommitted(&report_aggregate, time_info);
//   EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(kDayIndex));

//   // Check that calling observation generation the next day generates no observation.
//   time_info.day_index++;
//   status_or_observation = procedure->GenerateObservation(time_info, &report_aggregate);
//   ASSERT_EQ(status_or_observation.status().error_code(), StatusCode::OK);
//   EXPECT_EQ(status_or_observation.ValueOrDie(), nullptr);
// }

}  // namespace cobalt::local_aggregation
