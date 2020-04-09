// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregate_storage.h"

#include "absl/strings/numbers.h"
#include "absl/strings/str_join.h"
#include "src/logger/project_context_factory.h"
#include "src/logging.h"

namespace cobalt::local_aggregation {

LocalAggregateStorage::LocalAggregateStorage(
    std::string base_directory, util::FileSystem *fs,
    const logger::ProjectContextFactory *global_project_context_factory)
    : base_directory_(std::move(base_directory)),
      fs_(fs),
      proto_store_(fs_),
      global_project_context_factory_(global_project_context_factory) {
  ReadFromDisk();
}

void LocalAggregateStorage::ReadFromDisk() {
  for (const auto &customer_folder : fs_->ListFiles(base_directory_).ConsumeValueOr({})) {
    auto customer_dir = absl::StrCat(base_directory_, "/", customer_folder);

    uint32_t customer_id;
    if (!absl::SimpleAtoi(customer_folder, &customer_id)) {
      LOG(WARNING) << "Found unparsable customer folder: " << customer_folder;
      continue;
    }

    for (const auto &project_folder : fs_->ListFiles(customer_dir).ConsumeValueOr({})) {
      auto project_dir = absl::StrCat(customer_dir, "/", project_folder);

      uint32_t project_id;
      if (!absl::SimpleAtoi(project_folder, &project_id)) {
        LOG(WARNING) << "Found unparsable project folder: " << project_folder;
        continue;
      }

      auto project_context =
          global_project_context_factory_->NewProjectContext(customer_id, project_id);
      if (!project_context) {
        LOG(WARNING) << "Found customer/project that is not present in the registry: "
                     << customer_id << " / " << project_id;
        // TODO(zmbush): Delete the directory, and all sub-files. For now, we just won't load them
        continue;
      }

      for (const auto &metric_file : fs_->ListFiles(project_dir).ConsumeValueOr({})) {
        uint32_t metric_id;
        if (!absl::SimpleAtoi(metric_file, &metric_id)) {
          LOG(WARNING) << "Found unparsable metric file: " << metric_id;
          continue;
        }

        auto status =
            proto_store_.Read(absl::StrCat(project_dir, "/", metric_file),
                              &aggregates_[std::make_tuple(customer_id, project_id, metric_id)]);
        if (!status.ok()) {
          LOG(WARNING) << "Failed to load aggregate file: " << project_dir << "/" << metric_file
                       << ": " << status.error_message();
        }
      }
    }
  }
}

MetricAggregate *LocalAggregateStorage::GetMetricAggregate(const uint32_t customer_id,
                                                           const uint32_t project_id,
                                                           const uint32_t metric_id) {
  auto aggregate = aggregates_.find(std::make_tuple(customer_id, project_id, metric_id));
  if (aggregate != aggregates_.end()) {
    return &aggregate->second;
  }
  return nullptr;
}

void LocalAggregateStorage::SnapshotMetricAggregate(const uint32_t customer_id,
                                                    const uint32_t project_id,
                                                    const uint32_t metric_id) {
  auto aggregate = aggregates_.find(std::make_tuple(customer_id, project_id, metric_id));
  if (aggregate != aggregates_.end()) {
    auto status = proto_store_.Write(
        absl::StrCat(base_directory_, "/", customer_id, "/", project_id, "/", metric_id),
        aggregate->second);

    if (!status.ok()) {
      LOG(WARNING) << "Failed to snapshot metric aggregate for (" << customer_id << ", "
                   << project_id << ", " << metric_id << ")";
    }
  }
}

}  // namespace cobalt::local_aggregation
