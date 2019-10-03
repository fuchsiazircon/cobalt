// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_COBALT_CONFIG_H_
#define COBALT_SRC_COBALT_CONFIG_H_

#include <chrono>
#include <string>

#include "src/registry/metric_definition.pb.h"

namespace cobalt::logger {

struct ObservationStoreConfig {
  size_t max_bytes_per_event;
  size_t max_bytes_per_envelope;
  size_t max_bytes_total;
  bool use_memory_observation_store;

  std::string root_directory;
  std::string name_prefix;
};

struct UploaderConfig {
  std::chrono::seconds target_interval;
  std::chrono::seconds min_interval;
  std::chrono::seconds initial_interval;
};

struct SystemDataConfig {
  std::string product_name;
  std::string board_name_suggestion;
  std::string version = "";
  ReleaseStage release_stage;
};

struct EventAggregatorConfig {
  size_t backfill_days;
  bool start_worker;
};

struct CobaltConfig {
  SystemDataConfig system_data;
  ObservationStoreConfig observation_store;
  UploaderConfig uploader;
  EventAggregatorConfig event_aggregator;
};

}  // namespace cobalt::logger

#endif  // COBALT_SRC_COBALT_CONFIG_H_
