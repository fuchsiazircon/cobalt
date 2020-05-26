// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/at_least_once_aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "src/registry/packed_event_codes.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AtLeastOnceAggregationProcedureTest, UpdateAggregate) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  auto report = metric->reports(kOccurrenceMetricUniqueDeviceCountsReportReportIndex);

  auto procedure = std::make_unique<AtLeastOnceAggregationProcedure>(*metric, report);

  const uint32_t kDayIndex = 10000;
  logger::EventRecord record(std::move(project), metric->id());
  record.event()->set_day_index(kDayIndex);
  auto* event = record.event()->mutable_occurrence_event();
  event->add_event_code(0);

  ReportAggregate aggregate;
  AggregationProcedure::TimeInfo info;
  uint32_t kNumEventCodes = 100;

  for (uint32_t i = 1; i <= kNumEventCodes; i++) {
    event->set_event_code(0, i);
    for (uint32_t j = 0; j < i; j++) {
      procedure->UpdateAggregate(info, record, &aggregate);
    }

    ASSERT_TRUE(
        aggregate.daily().by_day_index().at(kDayIndex).by_event_code().at(i).at_least_once());
  }
}


TEST(AtLeastOnceAggregationProcedureTest, GenerateObservations) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  auto report = metric->reports(kOccurrenceMetricUniqueDeviceCountsReportReportIndex);

  auto procedure = std::make_unique<AtLeastOnceAggregationProcedure>(*metric, report);

  const uint32_t kDayIndex = 10000;
  AggregationProcedure::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const uint32_t kNumEventCodes = 100;
  for (uint32_t i = 0; i < kNumEventCodes; i++) {
    (*(*report_aggregate.mutable_daily()->mutable_by_day_index())[kDayIndex].mutable_by_event_code())[i].set_at_least_once(true);
  }

  auto secret = system_data::ClientSecret::GenerateNewSecret();
  system_data::SystemData system_data("", "", ReleaseStage::GA);
  logger::Encoder encoder(secret, &system_data);
  auto observations_by_day_or = procedure->GenerateObservations(time_info, &encoder, &report_aggregate);
  ASSERT_TRUE(observations_by_day_or.ok());
  auto observations = std::move(observations_by_day_or.ValueOrDie());
  
  // Check that observation has all the data.
  ASSERT_EQ(observations.size(), 1u);
  ASSERT_EQ(observations.count(kDayIndex), 1);
  ASSERT_EQ(observations[kDayIndex].size(), 1u);
  
  auto obs = observations[kDayIndex][0].get();
  ASSERT_TRUE(obs->has_integer());
  auto integer_obs = obs->integer();
  ASSERT_EQ(integer_obs.values_size(), kNumEventCodes);
  
  std::set<uint32_t> obs_event_codes;
  for (auto val : integer_obs.values()) {
    uint32_t packed = config::PackEventCodes(val.event_codes());
    ASSERT_LT(packed, kNumEventCodes);
    obs_event_codes.insert(packed);
    ASSERT_EQ(val.value(), 1);
  }

  ASSERT_EQ(obs_event_codes.size(), kNumEventCodes);

  EXPECT_EQ(report_aggregate.daily().by_day_index().count(kDayIndex), 0u);

  // TODO(azani, pesk): Add tests for longer periods than 1 day.
}

}  // namespace cobalt::local_aggregation
