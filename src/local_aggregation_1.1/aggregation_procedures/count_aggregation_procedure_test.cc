// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/metadata_builder.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

class CountAggregationProcedureTest : public testing::TestAggregationProcedure {
 public:
  void AddEvents(uint32_t num_events, uint32_t hour_id, AggregationProcedure* procedure,
                 ReportAggregate* aggregate) {
    auto record = MakeEventRecord();
    record.event()->set_hour_id(hour_id);
    auto* event = record.event()->mutable_occurrence_event();
    event->add_event_code(0);

    for (uint32_t i = 1; i <= num_events; i++) {
      event->set_event_code(0, i);
      for (uint32_t j = 0; j < i; j++) {
        procedure->UpdateAggregate(record, aggregate);
      }

      ASSERT_EQ(aggregate->hourly().by_hour_id().at(hour_id).by_event_code().at(i).count(), i);
    }
  }
};

TEST_F(CountAggregationProcedureTest, UpdateAggregateWorks) {
  auto procedure = GetProcedureFor(kOccurrenceMetricMetricId,
                                   kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 100;
  const uint32_t kHourId = 1;
  AddEvents(kNumEventCodes, kHourId, procedure.get(), &aggregate);
  ASSERT_EQ(aggregate.hourly().by_hour_id().at(kHourId).by_event_code_size(), kNumEventCodes);
}

TEST_F(CountAggregationProcedureTest, GenerateObservationsWorks) {
  auto procedure = GetProcedureFor(kOccurrenceMetricMetricId,
                                   kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 10;
  const uint32_t kEndHourId = 10;
  for (auto hour_id = 1; hour_id <= kEndHourId; hour_id += 2) {
    AddEvents(kNumEventCodes, hour_id, procedure.get(), &aggregate);
  }

  AggregationProcedure::TimeInfo info;
  info.hour_id = kEndHourId;
  auto observations_by_day_or = GenerateObservations(info, procedure.get(), &aggregate);
  ASSERT_TRUE(observations_by_day_or.ok());

  auto observations_by_day = observations_by_day_or.ConsumeValueOrDie();
  ASSERT_EQ(observations_by_day.size(), 1);

  auto observation_day = std::move(observations_by_day[util::HourIdToDayIndex(kEndHourId)]);
  ASSERT_EQ(observation_day.size(), kEndHourId / 2);

  for (const auto& observation : observation_day) {
    ASSERT_TRUE(observation);
    ASSERT_EQ(observation->integer().values_size(), kNumEventCodes);

    for (const auto& value : observation->integer().values()) {
      ASSERT_EQ(value.event_codes(0), value.value());
    }
    ASSERT_EQ(aggregate.hourly().by_hour_id_size(), 0);
  }
}

}  // namespace cobalt::local_aggregation
