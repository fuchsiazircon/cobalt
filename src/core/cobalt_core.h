// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_CORE_COBALT_CORE_H_
#define COBALT_SRC_CORE_COBALT_CORE_H_

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>

#include "src/core/cobalt_config.h"
#include "src/lib/clearcut/http_client.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/local_aggregation/event_aggregator_mgr.h"
#include "src/logger/logger.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context.h"
#include "src/logger/undated_event_manager.h"
#include "src/observation_store/observation_store.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/system_data.h"
#include "src/uploader/shipping_manager.h"
#include "third_party/cobalt/src/logger/undated_event_manager.h"
#include "third_party/cobalt/src/system_data/system_data.h"

namespace cobalt::core {

class CobaltCore {
 public:
  struct LogSource {
    int32_t id;
    std::unique_ptr<util::EncryptedMessageMaker> encrypter;

    LogSource(int32_t id, std::unique_ptr<util::EncryptedMessageMaker> encrypter)
        : id(id), encrypter(std::move(encrypter)) {}
  };

  explicit CobaltCore(CobaltConfig cfg);

  std::unique_ptr<logger::Logger> MakeLogger(
      std::unique_ptr<logger::ProjectContext> project_context,
      logger::LoggerInterface *internal_logger = nullptr);

  void ResetLocalAggregation() { event_aggregator_manager_.Reset(); }

  observation_store::ObservationStore *observation_store() { return observation_store_.get(); }
  local_aggregation::EventAggregatorManager *event_aggregator_manager() {
    return &event_aggregator_manager_;
  }
  uploader::ShippingManager *shipping_manager() { return shipping_manager_.get(); }

  void ResetInternalMetrics(logger::LoggerInterface *internal_logger);

  void FlushUndatedEventManager(util::SystemClockInterface *system_clock,
                                logger::LoggerInterface *internal_logger);

  logger::UndatedEventManager *undated_event_manager() { return undated_event_manager_.get(); }

  system_data::SystemData *system_data() { return &system_data_; }

 private:
  static system_data::ClientSecret getClientSecret() {
    // TODO(rudominer): Generate a client secret only once, store it persistently and reuse it in
    // future instances.
    return system_data::ClientSecret::GenerateNewSecret();
  }

  system_data::SystemData system_data_;
  std::unique_ptr<observation_store::ObservationStore> observation_store_;
  std::unique_ptr<util::EncryptedMessageMaker> encrypt_to_analyzer_;
  std::unique_ptr<uploader::ShippingManager> shipping_manager_;
  std::vector<std::unique_ptr<util::EncryptedMessageMaker>> encrypt_to_shufflers_;
  logger::Encoder logger_encoder_;
  logger::ObservationWriter observation_writer_;
  local_aggregation::EventAggregatorManager event_aggregator_manager_;
  std::shared_ptr<logger::UndatedEventManager> undated_event_manager_;
  std::unique_ptr<util::ValidatedClockInterface> validated_clock_;
};

}  // namespace cobalt::core

#endif  // COBALT_SRC_CORE_COBALT_CORE_H_
