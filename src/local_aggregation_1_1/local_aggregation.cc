// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/local_aggregation.h"

#include <algorithm>
#include <memory>

#include "src/lib/statusor/status_macros.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1_1/local_aggregate_storage/local_aggregate_storage.h"
#include "src/logger/privacy_encoder.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/metadata_builder.h"
#include "src/pb/observation_batch.pb.h"
#include "src/public/lib/registry_identifiers.h"
#include "src/registry/report_definition.pb.h"
#include "src/system_data/system_data.h"

namespace cobalt::local_aggregation {

const LocalAggregation::StorageQuotas LocalAggregation::kDefaultStorageQuotas = {
    .per_project_reserved_bytes = size_t{1024} * 1024,   // Default to 1KiB
    .total_capacity_bytes = size_t{1024} * 1024 * 1024,  // Default to 1MiB
};

LocalAggregation::LocalAggregation(
    const CobaltConfig &cfg, const logger::ProjectContextFactory *global_project_context_factory,
    MetadataBuilder *metadata_builder, util::FileSystem *fs,
    const logger::ObservationWriter *observation_writer, StorageQuotas storage_quotas)
    : global_project_context_factory_(global_project_context_factory),
      aggregate_storage_(LocalAggregateStorage::New(
          cfg.local_aggregate_store_strategy, cfg.local_aggregate_store_dir, fs,
          global_project_context_factory, storage_quotas.per_project_reserved_bytes)),
      metadata_builder_(metadata_builder),
      observation_generator_(aggregate_storage_.get(), global_project_context_factory,
                             metadata_builder_, observation_writer,
                             logger::PrivacyEncoder::MakeSecurePrivacyEncoder(),
                             cfg.local_aggregation_backfill_days + 1),
      storage_quotas_(storage_quotas) {}

size_t LocalAggregation::SlushUsed() const { return aggregate_storage_->SlushUsed(); }

size_t LocalAggregation::SlushSize() const {
  return storage_quotas_.total_capacity_bytes -
         (storage_quotas_.per_project_reserved_bytes *
          global_project_context_factory_->ListProjects().size());
}

bool LocalAggregation::CanStore(lib::ProjectIdentifier project) const {
  size_t project_used = aggregate_storage_->AmountStored(project);
  if (project_used < storage_quotas_.per_project_reserved_bytes) {
    return true;
  }
  return SlushUsed() < SlushSize();
}

Status LocalAggregation::AddEvent(const logger::EventRecord &event_record) {
  if (IsDisabled()) {
    return Status::OkStatus();
  }

  lib::ProjectIdentifier proj = event_record.project_context()->Identifier();
  if (!CanStore(proj)) {
    return util::StatusBuilder(StatusCode::RESOURCE_EXHAUSTED,
                               "There is not enough space to add event: ")
        .AppendMsg(event_record)
        .WithContext("project_bytes", aggregate_storage_->AmountStored(proj))
        .WithContext("per_project_reserved_bytes", storage_quotas_.per_project_reserved_bytes)
        .WithContext("SlushUsed", SlushUsed())
        .WithContext("SlushSize", SlushSize())
        .Build();
  }

  CB_ASSIGN_OR_RETURN(LocalAggregateStorage::MetricAggregateRef aggregate,
                      aggregate_storage_->GetMetricAggregate(event_record.MetricIdentifier()));

  for (const auto &report : event_record.metric()->reports()) {
    // NOTE(fxbug.dev/87271): This is needed to clean up excess by_system_profiles in the aggregate
    // store. Do not delete unless you are *certain* there are no devices in the wild that still
    // need this cleanup
    aggregate.aggregate()->clear_deprecated_by_system_profile();

    CB_ASSIGN_OR_RETURN(std::unique_ptr<AggregationProcedure> procedure,
                        AggregationProcedure::Get(*event_record.metric(), report));
    if (procedure) {
      google::protobuf::Map<uint32_t, ReportAggregate> *by_report_id =
          aggregate.aggregate()->mutable_by_report_id();
      ReportAggregate &report_aggregate = (*by_report_id)[report.id()];
      procedure->UpdateAggregate(event_record, &report_aggregate);
    }
  }

  return aggregate.Save();
}

void LocalAggregation::Start(std::unique_ptr<util::SystemClockInterface> clock) {
  system_clock_ = std::move(clock);
  observation_generator_.Start(system_clock_.get());
}

void LocalAggregation::ShutDown() {
  observation_generator_.ShutDown();
  aggregate_storage_->ShutDown();
}

Status LocalAggregation::GenerateAggregatedObservations(util::TimeInfo utc, util::TimeInfo local) {
  return observation_generator_.GenerateObservationsOnce(utc, local);
}

void LocalAggregation::Disable(bool is_disabled) {
  LOG(INFO) << "LocalAggregation: " << (is_disabled ? "Disabling" : "Enabling")
            << " local aggregation.";
  is_disabled_ = is_disabled;
}

}  // namespace cobalt::local_aggregation
