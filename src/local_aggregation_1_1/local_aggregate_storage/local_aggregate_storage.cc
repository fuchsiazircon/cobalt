// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/local_aggregate_storage/local_aggregate_storage.h"

#include <memory>
#include <mutex>

#include "src/local_aggregation_1_1/local_aggregate_storage/delayed_local_aggregate_storage.h"
#include "src/local_aggregation_1_1/local_aggregate_storage/immediate_local_aggregate_storage.h"
#include "src/logging.h"
#include "src/public/lib/registry_identifiers.h"

namespace cobalt::local_aggregation {

std::unique_ptr<LocalAggregateStorage> LocalAggregateStorage::New(
    StorageStrategy strategy, std::string base_directory, util::FileSystem *fs,
    const logger::ProjectContextFactory *global_project_context_factory) {
  switch (strategy) {
    case StorageStrategy::Immediate:
      return std::make_unique<ImmediateLocalAggregateStorage>(std::move(base_directory), fs,
                                                              global_project_context_factory);

    case StorageStrategy::Delayed:
      return std::make_unique<DelayedLocalAggregateStorage>(std::move(base_directory), fs,
                                                            global_project_context_factory);
  }
}

std::tuple<uint32_t, bool> LocalAggregateStorage::GetIndexFromSeenSystemProfiles(
    const SystemProfile &profile) {
  std::shared_lock<std::shared_mutex> reader_lock_(seen_system_profiles_mutex_);
  const google::protobuf::RepeatedPtrField<SystemProfile> &existing_seen_profiles =
      seen_system_profiles()->profile();
  for (int i = 0; i < existing_seen_profiles.size(); i++) {
    const SystemProfile &seen_profile = existing_seen_profiles[i];
    if (profile.SerializeAsString() == seen_profile.SerializeAsString()) {
      return std::make_tuple(i, false);
    }
  }

  // Add new entry.
  reader_lock_.release();
  std::unique_lock<std::shared_mutex> writer_lock(seen_system_profiles_mutex_);
  seen_system_profiles()->add_profile()->CopyFrom(profile);
  return std::make_tuple(seen_system_profiles()->profile_size() - 1, true);
}

void LocalAggregateStorage::GCSeenSystemProfiles(
    const logger::ProjectContextFactory *global_project_context_factory) {
  std::unique_lock<std::shared_mutex> writer_lock(seen_system_profiles_mutex_);

  std::set<uint32_t> system_profile_index_set;
  for (lib::ProjectIdentifier project_id : global_project_context_factory->ListProjects()) {
    std::unique_ptr<logger::ProjectContext> project =
        global_project_context_factory->NewProjectContext(project_id);

    for (uint32_t metric_id : project->ListMetrics()) {
      lib::statusor::StatusOr<MetricAggregateRef> aggregate_or =
          GetMetricAggregate(project_id.customer_id(), project_id.project_id(), metric_id);
      if (!aggregate_or.ok()) {
        continue;
      }
      MetricAggregateRef aggregate = std::move(aggregate_or.ValueOrDie());
      for (const auto &[ix, _] : aggregate.aggregate()->by_system_profile()) {
        system_profile_index_set.insert(ix);
      }
    }
  }
  uint32_t num_dropped = 0;
  std::map<uint32_t, uint32_t> index_remap;
  for (int i = 0; i < seen_system_profiles()->profile_size(); i++) {
    if (system_profile_index_set.find(i) == system_profile_index_set.end()) {
      // This one is missing.
      num_dropped += 1;
    }
    index_remap[i] = i - num_dropped;
  }
  int i = 0;
  google::protobuf::RepeatedPtrField<SystemProfile> kept_profiles;
  for (auto &profile : *seen_system_profiles()->mutable_profile()) {
    if (system_profile_index_set.find(i) != system_profile_index_set.end()) {
      kept_profiles.Add()->Swap(&profile);
    }
    i++;
  }
  seen_system_profiles()->mutable_profile()->Swap(&kept_profiles);
  for (lib::ProjectIdentifier project_id : global_project_context_factory->ListProjects()) {
    std::unique_ptr<logger::ProjectContext> project =
        global_project_context_factory->NewProjectContext(project_id);

    for (uint32_t metric_id : project->ListMetrics()) {
      lib::statusor::StatusOr<MetricAggregateRef> aggregate_or =
          GetMetricAggregate(project_id.customer_id(), project_id.project_id(), metric_id);
      if (!aggregate_or.ok()) {
        continue;
      }
      MetricAggregateRef aggregate = std::move(aggregate_or.ValueOrDie());
      google::protobuf::Map<uint32_t, SystemProfileAggregate> remapped_aggregates;
      for (auto [ix, aggregate] : *aggregate.aggregate()->mutable_by_system_profile()) {
        remapped_aggregates[index_remap[ix]].Swap(&aggregate);
      }
      aggregate.aggregate()->mutable_by_system_profile()->swap(remapped_aggregates);
      aggregate.Save();
    }
  }
}

}  // namespace cobalt::local_aggregation
