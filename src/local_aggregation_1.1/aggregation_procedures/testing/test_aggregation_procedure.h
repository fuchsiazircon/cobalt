// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/metadata_builder.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation::testing {

class TestAggregationProcedure : public ::testing::Test {
 public:
  TestAggregationProcedure() {
    global_project_context_factory_ =
        logger::ProjectContextFactory::CreateFromCobaltRegistryBase64(kCobaltRegistryBase64);
  }

  std::unique_ptr<AggregationProcedure> GetProcedureFor(uint32_t metric_id, uint32_t report_index) {
    current_metric_id_ = metric_id;
    current_report_index_ = report_index;

    auto project = global_project_context_factory_->NewProjectContext(kCustomerId, kProjectId);
    const auto* metric = project->GetMetric(current_metric_id_);
    auto report = metric->reports(current_report_index_);

    return AggregationProcedure::Get(*metric, report);
  }

  logger::EventRecord MakeEventRecord() {
    return logger::EventRecord(
        global_project_context_factory_->NewProjectContext(kCustomerId, kProjectId),
        current_metric_id_);
  }

  lib::statusor::StatusOr<AggregationProcedure::GeneratedObservations> GenerateObservations(
      AggregationProcedure::TimeInfo info, AggregationProcedure* procedure,
      ReportAggregate* aggregate) {
    auto secret = system_data::ClientSecret::GenerateNewSecret();
    system_data::SystemData system_data("", "", ReleaseStage::GA);
    MetadataBuilder metadata_builder(&system_data, "", nullptr);
    logger::Encoder encoder(secret, &metadata_builder);

    return procedure->GenerateObservations(info, &encoder, aggregate);
  }

 private:
  std::unique_ptr<logger::ProjectContextFactory> global_project_context_factory_;
  uint32_t current_metric_id_;
  uint32_t current_report_index_;
};

}  // namespace cobalt::local_aggregation::testing
