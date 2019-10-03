// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_CORE_COBALT_CONFIG_H_
#define COBALT_SRC_CORE_COBALT_CONFIG_H_

#include <memory>

#include "src/lib/clearcut/http_client.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/lib/util/file_system.h"
#include "src/logger/project_context.h"
#include "src/registry/metric_definition.pb.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/configuration_data.h"

namespace cobalt::core {

constexpr char kClearcutEndpoint[] = "https://play.googleapis.com/staging/log";

struct CobaltConfig {
  std::string product_name = "core";
  std::string board_name_suggestion = "";
  std::string version = "";
  ReleaseStage release_stage = ReleaseStage::GA;

  std::function<std::unique_ptr<util::FileSystem>()> make_file_system;
  bool use_memory_observation_store = false;
  size_t max_bytes_per_event;
  size_t max_bytes_per_envelope;
  size_t max_bytes_total;
  std::string observation_store_directory;

  std::string local_aggregate_proto_store_path;
  std::string obs_history_proto_store_path;

  std::chrono::seconds target_interval;
  std::chrono::seconds min_interval;
  std::chrono::seconds initial_interval;

  std::vector<system_data::Environment> environments;
  std::vector<std::unique_ptr<util::EncryptedMessageMaker>> encrypt_to_shufflers;
  std::unique_ptr<util::EncryptedMessageMaker> encrypt_to_analyzer;

  std::string clearcut_endpoint = kClearcutEndpoint;
  std::unique_ptr<lib::clearcut::HTTPClient> http_client;
  size_t clearcut_max_retries;
  std::string local_shipping_manager_path;

  std::string api_key;
  system_data::ClientSecret client_secret;
  std::unique_ptr<logger::ProjectContext> internal_logger_project_context;

  size_t local_aggregation_backfill_days;

  util::ValidatedClockInterface* validated_clock;

  bool IsLocal() const;
};

}  // namespace cobalt::core

#endif  // COBALT_SRC_CORE_COBALT_CONFIG_H_
