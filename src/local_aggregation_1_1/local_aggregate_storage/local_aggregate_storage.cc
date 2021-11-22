// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/local_aggregate_storage/local_aggregate_storage.h"

#include <memory>

#include "src/local_aggregation_1_1/local_aggregate_storage/delayed_local_aggregate_storage.h"
#include "src/local_aggregation_1_1/local_aggregate_storage/immediate_local_aggregate_storage.h"
#include "src/logging.h"

namespace cobalt::local_aggregation {

std::unique_ptr<LocalAggregateStorage> LocalAggregateStorage::New(
    StorageStrategy strategy, std::string base_directory, util::FileSystem* fs,
    const logger::ProjectContextFactory* global_project_context_factory,
    int64_t per_project_reserved_bytes) {
  switch (strategy) {
    case StorageStrategy::Immediate:
      return std::make_unique<ImmediateLocalAggregateStorage>(std::move(base_directory), fs,
                                                              global_project_context_factory,
                                                              per_project_reserved_bytes);

    case StorageStrategy::Delayed:
      return std::make_unique<DelayedLocalAggregateStorage>(std::move(base_directory), fs,
                                                            global_project_context_factory,
                                                            per_project_reserved_bytes);
  }
}

bool LocalAggregateStorage::MigrateStoredData(MetricAggregate& metric) {
  bool changed = false;

  if (metric.deprecated_by_system_profile_size() > 0) {
    // NOTE(fxbug.dev/87271): This is needed to clean up excess by_system_profiles in the aggregate
    // store. Do not delete unless you are *certain* there are no devices in the wild that still
    // need this cleanup
    metric.clear_deprecated_by_system_profile();
    changed = true;
    LOG(INFO) << "Cleared the local aggregate data storage use of the DEPRECATED_by_system_profile "
                 "field.";
  }

  for (auto& [report_id, report] : *metric.mutable_by_report_id()) {
    if (report.has_daily()) {
      uint32_t last_day_index = report.daily().last_day_index();
      for (auto& [day_index, event_code_aggregate] :
           *report.mutable_daily()->mutable_by_day_index()) {
        for (EventCodesAggregateData& data : *event_code_aggregate.mutable_by_event_code()) {
          // Migration from deprecated_at_least_once boolean to new AtLeastOnce message.
          if (data.data().deprecated_at_least_once()) {
            changed = true;
            data.mutable_data()->clear_deprecated_at_least_once();
            data.mutable_data()->mutable_at_least_once()->set_at_least_once(true);
            data.mutable_data()->mutable_at_least_once()->set_last_day_index(last_day_index);
            LOG(INFO) << "Migrated the local aggregate data to use the new AtLeastOnce "
                         "message for report: "
                      << report_id;
          }
        }
      }
    }
    if (report.has_hourly()) {
      for (auto& [hour_id, event_code_aggregate] : *report.mutable_hourly()->mutable_by_hour_id()) {
        for (EventCodesAggregateData& data : *event_code_aggregate.mutable_by_event_code()) {
          // Migration from deprecated_at_least_once boolean to new AtLeastOnce message.
          if (data.data().deprecated_at_least_once()) {
            changed = true;
            data.mutable_data()->clear_deprecated_at_least_once();
            data.mutable_data()->mutable_at_least_once()->set_at_least_once(true);
            LOG(INFO) << "Migrated the local aggregate data to use the new AtLeastOnce "
                         "message for report: "
                      << report_id;
          }
        }
      }
    }
  }
  return changed;
}

void LocalAggregateStorage::UpdateProjectSizeBy(lib::ProjectIdentifier proj,
                                                int64_t size_increase) {
  // If the size hasn't changed, nothing needs to be done.
  if (size_increase == 0) {
    return;
  }
  auto locked = byte_tracking_.lock();
  locked->total += size_increase;

  // Subtract current slush usage for project.
  if (locked->total_per_project[proj] > per_project_reserved_bytes_) {
    locked->total_slush -= locked->total_per_project[proj] - per_project_reserved_bytes_;
  }

  locked->total_per_project[proj] += size_increase;
  // This shouldn't happen, but a negative total_per_project is very undesirable.
  if (locked->total_per_project[proj] < 0) {
    LOG(ERROR) << "More data was deleted from a project than was previously present. This "
                  "represents a bug in Cobalt.";
    locked->total_per_project[proj] = 0;
  }

  // Add current slush usage for project.
  if (locked->total_per_project[proj] > per_project_reserved_bytes_) {
    locked->total_slush += locked->total_per_project[proj] - per_project_reserved_bytes_;
  }
}

}  // namespace cobalt::local_aggregation
