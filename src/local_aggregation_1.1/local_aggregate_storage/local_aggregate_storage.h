// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_LOCAL_AGGREGATE_STORAGE_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_LOCAL_AGGREGATE_STORAGE_H_

#include <mutex>

#include "src/lib/statusor/statusor.h"
#include "src/lib/util/file_system.h"
#include "src/lib/util/status.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/logger/project_context_factory.h"

namespace cobalt::local_aggregation {

class LocalAggregateStorage {
 public:
  enum class StorageStrategy {
    Immediate,
    Delayed,
  };

  class MetricAggregateRef {
   public:
    MetricAggregateRef(uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
                       MetricAggregate *aggregate, LocalAggregateStorage *self, std::mutex &mutex)
        : customer_id_(customer_id),
          project_id_(project_id),
          metric_id_(metric_id),
          aggregate_(aggregate),
          self_(self),
          lock_(mutex) {}

    MetricAggregate *aggregate() { return aggregate_; }
    util::Status Save() {
      return self_->SaveMetricAggregate(customer_id_, project_id_, metric_id_);
    }

   private:
    uint32_t customer_id_;
    uint32_t project_id_;
    uint32_t metric_id_;

    MetricAggregate *aggregate_;
    LocalAggregateStorage *self_;
    std::unique_lock<std::mutex> lock_;
  };

  static std::unique_ptr<LocalAggregateStorage> New(
      StorageStrategy strategy, std::string base_directory, util::FileSystem *fs,
      const logger::ProjectContextFactory *global_project_context_factory);

  // GetMetricAggregate returns a pointer to the live, mutable MetricAggregate that was requested.
  // If no such aggregate exists, nullptr will be returned.
  //
  // Note: After modifying the MetricAggregate returned by this function, the user is expected to
  // call 'SaveMetricAggregate' so that the modified values can be persisted to disk.
  virtual lib::statusor::StatusOr<MetricAggregateRef> GetMetricAggregate(uint32_t customer_id,
                                                                         uint32_t project_id,
                                                                         uint32_t metric_id) = 0;

  virtual ~LocalAggregateStorage() = default;

 protected:
  // SaveMetricAggregate writes the current state of the MetricAggregate for the given
  // (customer, project, metric) tuple to disk.
  //
  // Note: This should be called after modifying the MetricAggregate returned by GetMetricAggregate.
  virtual util::Status SaveMetricAggregate(uint32_t customer_id, uint32_t project_id,
                                           uint32_t metric_id) = 0;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATE_STORAGE_LOCAL_AGGREGATE_STORAGE_H_
