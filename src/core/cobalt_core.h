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
#include "third_party/cobalt/src/logger/logger.h"

namespace cobalt::core {

// CobaltCore is the primary public interface for Cobalt on client platforms.
//
// It is constructed using a CobaltConfig struct, which provides all available customization options
// for the behavior of Cobalt.
class CobaltCore {
 public:
  explicit CobaltCore(CobaltConfig cfg);

  // MakeLogger returns a new instance of a Logger object based on the provided |project_context|.
  std::unique_ptr<logger::Logger> MakeLogger(
      std::unique_ptr<logger::ProjectContext> project_context);

  // SystemClockIsAccurate lets CobaltCore know that it no longer needs to maintain an
  // UndatedEventManager, and can flush the data from it into the observation store.
  //
  // This method should be used at most once in the lifetime of a CobaltCore object.
  void SystemClockIsAccurate(util::SystemClockInterface *system_clock);

  // StartEventAggregator starts the worker thread for the EventAggregator, passing the accurate
  // |system_clock| down.
  void StartEventAggregator(std::unique_ptr<util::SystemClockInterface> system_clock);

  // system_data returns a pointer to the internal SystemData object. This should only be used for
  // updating the Expirement state or channel in SystemData.
  system_data::SystemData *system_data() { return &system_data_; }

 private:
  friend class internal::RealLoggerFactory;

  observation_store::ObservationStore *observation_store() { return observation_store_.get(); }

  local_aggregation::EventAggregatorManager *event_aggregator_manager() {
    return &event_aggregator_manager_;
  }

  uploader::ShippingManager *shipping_manager() { return shipping_manager_.get(); }

  logger::UndatedEventManager *undated_event_manager() { return undated_event_manager_.get(); }

  void ResetLocalAggregation() { event_aggregator_manager_.Reset(); }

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
  std::unique_ptr<logger::Logger> internal_logger_;
};

}  // namespace cobalt::core

#endif  // COBALT_SRC_CORE_COBALT_CORE_H_
