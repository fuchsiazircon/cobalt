// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation/event_aggregator_mgr.h"

#include <memory>

#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/file_system.h"

namespace cobalt::local_aggregation {

using util::ConsistentProtoStore;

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

EventAggregatorManager::EventAggregatorManager(
    EventAggregatorManager::Config config, const logger::Encoder* encoder,
    const logger::ObservationWriter* observation_writer,
    const std::function<std::unique_ptr<util::FileSystem>()>& make_file_system)
    : encoder_(encoder),
      observation_writer_(observation_writer),
      cfg_(std::move(config)),
      owned_local_aggregate_proto_store_(
          new ConsistentProtoStore(cfg_.local_aggregate_proto_store_path, make_file_system())),
      owned_obs_history_proto_store_(
          new ConsistentProtoStore(cfg_.obs_history_proto_store_path, make_file_system())) {
  Reset();
}

void EventAggregatorManager::Start(std::unique_ptr<util::SystemClockInterface> clock) {
  event_aggregator_->Start(std::move(clock));
}

void EventAggregatorManager::Reset() {
  event_aggregator_ = std::make_unique<EventAggregator>(
      encoder_, observation_writer_, owned_local_aggregate_proto_store_.get(),
      owned_obs_history_proto_store_.get(), cfg_.backfill_days, cfg_.aggregate_backup_interval,
      cfg_.generate_obs_interval, cfg_.gc_interval);
}

}  // namespace cobalt::local_aggregation
