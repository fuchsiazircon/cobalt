// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/metadata_builder.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AggregationProcedure, GetWorks) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, kProjectId);
  const auto* metric = project->GetMetric(kOccurrenceMetricMetricId);
  auto report = metric->reports(kOccurrenceMetricFleetwideOccurrenceCountsReportReportIndex);

  ASSERT_NE(AggregationProcedure::Get(*metric, report), nullptr);
}

TEST(CountAggregationProcedure, Works) {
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
  MetadataBuilder metadata_builder(&system_data, "", nullptr);
  logger::Encoder encoder(secret, &metadata_builder);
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
