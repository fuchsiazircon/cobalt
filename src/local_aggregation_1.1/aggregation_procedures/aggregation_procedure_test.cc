// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/at_least_once_aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AggregationProcedure, GetAggregationProcedure_COUNT) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  auto report = metric->reports(kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ASSERT_NE(AggregationProcedure::Get(*metric, report), nullptr);
}

TEST(AggregationProcedure, GetAggregationProcedure_AT_LEAST_ONCE) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  auto report = metric->reports(kOccurrenceMetricUniqueDeviceCountsReportReportIndex);

  auto proc = AggregationProcedure::Get(*metric, report);
  ASSERT_NE(proc, nullptr);
  ASSERT_EQ(proc->DebugString(), "AT_LEAST_ONCE");
}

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
}

  
TEST(CountAggregationProcedureTest, Works) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  const auto& report = metric->reports(kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  auto procedure = AggregationProcedure::Get(*metric, report);
  logger::EventRecord record(std::move(project), metric->id());
  auto* event = record.event()->mutable_occurrence_event();
  event->add_event_code(0);

  ReportAggregate aggregate;
  const uint32_t kNumEventCodes = 100;
  AggregationProcedure::TimeInfo info;
  info.hour_index = 1;

  for (uint32_t i = 1; i <= kNumEventCodes; i++) {
    event->set_event_code(0, i);
    for (uint32_t j = 0; j < i; j++) {
      procedure->UpdateAggregate(info, record, &aggregate);
    }

    ASSERT_EQ(aggregate.hourly().by_hour_index().at(info.hour_index).by_event_code().at(i).count(),
              i);
  }

  auto secret = system_data::ClientSecret::GenerateNewSecret();
  system_data::SystemData system_data("", "", ReleaseStage::GA);
  logger::Encoder encoder(secret, &system_data);
  auto observations_by_day_or = procedure->GenerateObservations(info, &encoder, &aggregate);
  ASSERT_TRUE(observations_by_day_or.ok());

  auto observations_by_day = observations_by_day_or.ConsumeValueOrDie();
  ASSERT_EQ(observations_by_day.size(), 1);

  auto observation_day = std::move(observations_by_day[util::HourIndexToDayIndex(info.hour_index)]);
  ASSERT_EQ(observation_day.size(), 1);

  auto observation = std::move(observation_day[0]);
  ASSERT_TRUE(observation);
  ASSERT_EQ(observation->integer().values_size(), kNumEventCodes);

  for (const auto& value : observation->integer().values()) {
    ASSERT_EQ(value.event_codes(0), value.value());
  }
  ASSERT_EQ(aggregate.hourly().by_hour_index_size(), 0);
}

}  // namespace cobalt::local_aggregation
