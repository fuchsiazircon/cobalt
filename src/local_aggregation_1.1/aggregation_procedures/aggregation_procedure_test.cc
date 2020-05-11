// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/event_record.h"
#include "src/logger/project_context_factory.h"
#include "src/registry/packed_event_codes.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/system_data.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(AggregationProcedure, GetWorks) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, 1);
  const auto* metric = project->GetMetric(1);
  const auto& report = metric->reports(0);

  ASSERT_NE(AggregationProcedure::Get(*metric, report), nullptr);
}

TEST(CountAggregationProcedure, Works) {
  auto global_project_context_factory =
      logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);

  auto project = global_project_context_factory->NewProjectContext(kCustomerId, 1);
  const auto* metric = project->GetMetric(1);
  auto metric_ref = project->RefMetric(metric);
  const auto& report = metric->reports(0);

  auto procedure = AggregationProcedure::Get(*metric, report);
  logger::EventRecord record(std::move(project), metric->id());
  auto* event = record.event()->mutable_occurrence_event();
  event->add_event_code(1);
  event->add_event_code(2);

  ReportAggregate aggregate;

  procedure->UpdateAggregate(record, &aggregate);
  procedure->UpdateAggregate(record, &aggregate);
  procedure->UpdateAggregate(record, &aggregate);

  ASSERT_EQ(aggregate.by_event_code()
                .at(config::PackEventCodes(record.event()->occurrence_event().event_code()))
                .current_hour()
                .count(),
            3);

  event->add_event_code(3);

  procedure->UpdateAggregate(record, &aggregate);
  procedure->UpdateAggregate(record, &aggregate);

  ASSERT_EQ(aggregate.by_event_code()
                .at(config::PackEventCodes(record.event()->occurrence_event().event_code()))
                .current_hour()
                .count(),
            2);

  AggregationProcedure::TimeInfo info;
  auto secret = system_data::ClientSecret::GenerateNewSecret();
  system_data::SystemData system_data("", "", ReleaseStage::GA);
  logger::Encoder encoder(secret, &system_data);
  auto result =
      procedure->MaybeGenerateObservations(metric_ref, &report, info, &encoder, &aggregate);

  ASSERT_EQ(result.size(), 2);

  ASSERT_EQ(aggregate.by_event_code()
                .at(config::PackEventCodes(record.event()->occurrence_event().event_code()))
                .current_hour()
                .count(),
            0);
}

}  // namespace cobalt::local_aggregation
