// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_

#include <cstdint>
#include <string>

#include "src/lib/util/file_system.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"

namespace cobalt::local_aggregation {

class LocalAggregateStorage {
 public:
  LocalAggregateStorage(const std::string &base_directory, util::FileSystem *fs);

  MetricAggregate *GetMetricAggregate(const uint32_t customer_id, const uint32_t project_id,
                                      const uint32_t metric_id);

  void SnapshotMetricAggregate(const uint32_t customer_id, const uint32_t project_id,
                               const uint32_t metric_id);

 private:
  const std::string base_directory_;
  util::FileSystem *fs_;
  std::map<std::tuple<uint32_t, uint32_t, uint32_t>, MetricAggregate> aggregates_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_H_
