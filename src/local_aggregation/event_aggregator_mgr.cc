// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation/event_aggregator_mgr.h"

#include <memory>

#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/file_system.h"

namespace cobalt::local_aggregation {

using util::ConsistentProtoStore;

const std::chrono::seconds EventAggregatorManager::kDefaultAggregateBackupInterval =
    std::chrono::minutes(1);
const std::chrono::seconds EventAggregatorManager::kDefaultGenerateObsInterval =
    std::chrono::hours(1);
const std::chrono::seconds EventAggregatorManager::kDefaultGCInterval = std::chrono::hours(24);

EventAggregatorManager::EventAggregatorManager(const logger::Encoder* encoder,
                                               const logger::ObservationWriter* observation_writer,
                                               ConsistentProtoStore* local_aggregate_proto_store,
                                               ConsistentProtoStore* obs_history_proto_store,
                                               const size_t backfill_days,
                                               const std::chrono::seconds aggregate_backup_interval,
                                               const std::chrono::seconds generate_obs_interval,
                                               const std::chrono::seconds gc_interval) {
  event_aggregator_ = std::make_unique<EventAggregator>(
      encoder, observation_writer, local_aggregate_proto_store, obs_history_proto_store,
      backfill_days, aggregate_backup_interval, generate_obs_interval, gc_interval);
}

EventAggregatorManager::EventAggregatorManager(const core::CobaltConfig& cfg,
                                               const logger::Encoder* encoder,
                                               const logger::ObservationWriter* observation_writer)
    : encoder_(encoder),
      observation_writer_(observation_writer),
      backfill_days_(cfg.local_aggregation_backfill_days),
      owned_local_aggregate_proto_store_(
          new ConsistentProtoStore(cfg.local_aggregate_proto_store_path, cfg.make_file_system())),
      owned_obs_history_proto_store_(
          new ConsistentProtoStore(cfg.obs_history_proto_store_path, cfg.make_file_system())) {
  Reset();
}

void EventAggregatorManager::Start(std::unique_ptr<util::SystemClockInterface> clock) {
  event_aggregator_->Start(std::move(clock));
}

void EventAggregatorManager::Reset() {
  event_aggregator_ = std::make_unique<EventAggregator>(
      encoder_, observation_writer_, owned_local_aggregate_proto_store_.get(),
      owned_obs_history_proto_store_.get(), backfill_days_, kDefaultAggregateBackupInterval,
      kDefaultGenerateObsInterval, kDefaultGCInterval);
}

}  // namespace cobalt::local_aggregation
