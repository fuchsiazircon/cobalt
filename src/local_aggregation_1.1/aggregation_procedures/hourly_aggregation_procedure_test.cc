// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/hourly_aggregation_procedure.h"

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/observation2.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

class FakeCountAggregationProcedure : public HourlyAggregationProcedure {
 public:
  void UpdateHourlyAggregate(const logger::EventRecord &event_record,
                             EventCodeAggregate *aggregate) override {
    update_hourly_aggregate_called_times_ += 1;
    auto &data =
        (*aggregate
              ->mutable_by_event_code())[event_record.event()->occurrence_event().event_code(0)];

    data.set_count(data.count() + 1);
  }

  lib::statusor::StatusOr<std::unique_ptr<Observation>> GenerateHourlyObservation(
      const logger::Encoder * /* encoder */, EventCodeAggregate * /* aggregate */) override {
    generate_hourly_observation_called_times_ += 1;
    return std::make_unique<Observation>();
  }

  [[nodiscard]] std::string DebugString() const override { return "FAKE_COUNT"; }

 private:
  friend class HourlyAggregationProcedureTest;
  uint32_t update_hourly_aggregate_called_times_ = 0;
  uint32_t generate_hourly_observation_called_times_ = 0;
};

class HourlyAggregationProcedureTest : public testing::TestAggregationProcedure {
 public:
  std::unique_ptr<AggregationProcedure> GetProcedureFor(uint32_t metric_id,
                                                        uint32_t report_index) override {
    testing::TestAggregationProcedure::GetProcedureFor(
        metric_id, report_index);  // Intentionally drop this value
    auto procedure = std::make_unique<FakeCountAggregationProcedure>();
    current_procedure_ = procedure.get();

    return procedure;
  }

  uint32_t UpdateHourlyAggregateCallCount() {
    if (!current_procedure_) {
      return 0;
    }
    return current_procedure_->update_hourly_aggregate_called_times_;
  }

  uint32_t GenerateHourlyObservationCallCount() {
    if (!current_procedure_) {
      return 0;
    }
    return current_procedure_->generate_hourly_observation_called_times_;
  }

 private:
  FakeCountAggregationProcedure *current_procedure_;
};

TEST_F(HourlyAggregationProcedureTest, UpdateAggregateWorks) {
  auto procedure = GetProcedureFor(kOccurrenceMetricMetricId,
                                   kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 100;
  const uint32_t kHourId = 1;
  AddOccurrenceEvents(kNumEventCodes, kHourId, procedure.get(), &aggregate);
  ASSERT_EQ(UpdateHourlyAggregateCallCount(), 5050 /* The 100th triangular number */);
}

TEST_F(HourlyAggregationProcedureTest, GenerateObservationsWorks) {
  auto procedure = GetProcedureFor(kOccurrenceMetricMetricId,
                                   kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 10;
  const uint32_t kEndHourId = 10;
  for (auto hour_id = 1; hour_id <= kEndHourId; hour_id += 2) {
    AddOccurrenceEvents(kNumEventCodes, hour_id, procedure.get(), &aggregate);
  }

  AggregationProcedure::TimeInfo info;
  info.hour_id = kEndHourId;
  auto observations_by_day_or = GenerateObservations(info, procedure.get(), &aggregate);

  ASSERT_EQ(GenerateHourlyObservationCallCount(), kEndHourId / 2);
}

}  // namespace cobalt::local_aggregation
