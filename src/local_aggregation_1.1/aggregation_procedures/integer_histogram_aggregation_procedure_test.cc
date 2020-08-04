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

class IntegerHistogramAggregationProcedureTest : public testing::TestAggregationProcedure {
 public:
  void LogIntegerEvents(uint32_t hour_id, uint32_t num_event_codes, AggregationProcedure* procedure,
                        ReportAggregate* aggregate) {
    logger::EventRecord record =
        MakeEventRecord(AggregationProcedure::TimeInfo::FromHourId(hour_id));
    IntegerEvent* event = record.event()->mutable_integer_event();
    event->add_event_code(0);
    for (int i = 0; i < num_event_codes; i++) {
      event->set_event_code(0, i);
      event->set_value(i);
      procedure->UpdateAggregate(record, aggregate);
    }
  }
};

TEST_F(IntegerHistogramAggregationProcedureTest, UpdateAggregateWorks) {
  auto procedure =
      GetProcedureFor(kIntegerMetricMetricId, kIntegerMetricFleetwideHistogramsReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 100;
  const uint32_t kHourId = 1;
  LogIntegerEvents(kHourId, kNumEventCodes, procedure.get(), &aggregate);

  ASSERT_EQ(aggregate.hourly().by_hour_id_size(), 1);
  ASSERT_EQ(aggregate.hourly().by_hour_id().at(kHourId).by_event_code_size(), kNumEventCodes);
}

TEST_F(IntegerHistogramAggregationProcedureTest, GenerateObservationWorks) {
  auto procedure =
      GetProcedureFor(kIntegerMetricMetricId, kIntegerMetricFleetwideHistogramsReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 10;
  const uint32_t kEndHourId = 11;
  for (auto hour_id = 1; hour_id <= kEndHourId; hour_id += 2) {
    LogIntegerEvents(hour_id, kNumEventCodes, procedure.get(), &aggregate);
  }

  auto observation_or = GenerateObservation(AggregationProcedure::TimeInfo::FromHourId(kEndHourId),
                                            procedure.get(), &aggregate);
  ASSERT_TRUE(observation_or.ok());

  auto observation = observation_or.ConsumeValueOrDie();

  // Should only generate for kEndHourId
  ASSERT_TRUE(observation);
  ASSERT_EQ(observation->index_histogram().index_histograms_size(), kNumEventCodes);

  for (const auto& value : observation->index_histogram().index_histograms()) {
    ASSERT_EQ(value.bucket_indices(0), value.event_codes(0));
    ASSERT_EQ(value.bucket_counts(0), 1);
  }
  ASSERT_EQ(aggregate.hourly().by_hour_id_size(), 0);
}

}  // namespace cobalt::local_aggregation
