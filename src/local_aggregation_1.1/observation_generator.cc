// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/observation_generator.h"

#include "src/local_aggregation_1.1/local_aggregate_storage.h"
#include "src/local_aggregation_1.1/report_aggregator.h"
#include "src/logger/observation_writer.h"

namespace cobalt::local_aggregation {

ObservationGenerator::ObservationGenerator(
    LocalAggregateStorage* aggregate_storage, const logger::Encoder* encoder,
    const logger::ProjectContextFactory* global_project_context_factory,
    const logger::ObservationWriter* observation_writer)
    : aggregate_storage_(aggregate_storage),
      encoder_(encoder),
      global_project_context_factory_(global_project_context_factory),
      observation_writer_(observation_writer) {}

logger::Status ObservationGenerator::GenerateObservations() {
  for (auto& project_id : global_project_context_factory_->ListProjects()) {
    auto project = global_project_context_factory_->NewProjectContext(std::get<0>(project_id),
                                                                      std::get<1>(project_id));

    for (auto& metric_id : project->ListMetrics()) {
      auto metric = project->GetMetric(metric_id);
      auto aggregate = aggregate_storage_->GetMetricAggregate(
          project->project().customer_id(), project->project().project_id(), metric->id());

      for (auto& report : metric->reports()) {
        auto aggregator = ReportAggregator::Get(*metric, report);

        if (aggregator) {
          auto encoded_observation = aggregator->MaybeGenerateObservation(
              &aggregate->mutable_by_report_id()->at(report.id()), encoder_);

          if (encoded_observation) {
            auto status = observation_writer_->WriteObservation(
                *encoded_observation->observation, std::move(encoded_observation->metadata));
            if (status != logger::kOK) {
              return status;
            }
          }
        }
      }
    }
  }

  return logger::kOK;
}

}  // namespace cobalt::local_aggregation
