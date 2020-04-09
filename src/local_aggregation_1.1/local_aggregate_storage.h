// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_

#include <cstdint>
#include <string>

#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/file_system.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/logger/project_context_factory.h"
#include "src/registry/cobalt_registry.pb.h"

namespace cobalt::local_aggregation {

class LocalAggregateStorage {
 public:
  LocalAggregateStorage(std::string base_directory, util::FileSystem *fs,
                        const logger::ProjectContextFactory *global_project_context_factory);

  MetricAggregate *GetMetricAggregate(const uint32_t customer_id, const uint32_t project_id,
                                      const uint32_t metric_id);

  void SnapshotMetricAggregate(const uint32_t customer_id, const uint32_t project_id,
                               const uint32_t metric_id);

 private:
  void ReadFromDisk();
  void CreateNewFiles();

  const std::string base_directory_;
  util::FileSystem *fs_;
  util::ConsistentProtoStore proto_store_;
  const logger::ProjectContextFactory *global_project_context_factory_;
  std::map<std::tuple<uint32_t, uint32_t, uint32_t>, MetricAggregate> aggregates_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_
