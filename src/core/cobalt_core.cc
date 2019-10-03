// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/core/cobalt_core.h"

#include <memory>

#include "src/lib/clearcut/http_client.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/logger/project_context.h"
#include "src/observation_store/file_observation_store.h"
#include "src/observation_store/memory_observation_store.h"
#include "src/observation_store/observation_store.h"
#include "src/uploader/shipping_manager.h"

namespace cobalt::core {

namespace {

std::unique_ptr<observation_store::ObservationStore> NewObservationStore(const CobaltConfig &cfg) {
  if (cfg.use_memory_observation_store) {
    return std::make_unique<observation_store::MemoryObservationStore>(
        cfg.max_bytes_per_event, cfg.max_bytes_per_envelope, cfg.max_bytes_total);
  } else {
    return std::make_unique<observation_store::FileObservationStore>(
        cfg.max_bytes_per_event, cfg.max_bytes_per_envelope, cfg.max_bytes_total,
        cfg.make_file_system(), cfg.observation_store_directory, "V1 FileObservationStore");
  }
}

std::unique_ptr<util::EncryptedMessageMaker> GetEncryptToAnalyzer(CobaltConfig *cfg) {
  if (cfg->IsLocal()) {
    return util::EncryptedMessageMaker::MakeUnencrypted();
  } else {
    return std::move(cfg->encrypt_to_analyzer);
  }
}

std::unique_ptr<uploader::ShippingManager> NewShippingManager(
    CobaltConfig *cfg, observation_store::ObservationStore *observation_store,
    util::EncryptedMessageMaker *encrypt_to_analyzer) {
  if (cfg->IsLocal()) {
    CHECK(cfg->environments.size() == 1)
        << "Only one backend environment is supported if one is LOCAL.";
    return std::make_unique<uploader::LocalShippingManager>(
        observation_store, cfg->local_shipping_manager_path, cfg->make_file_system());
  } else {
    auto shipping_manager = std::make_unique<uploader::ClearcutV1ShippingManager>(
        uploader::UploadScheduler(cfg->target_interval, cfg->min_interval, cfg->initial_interval),
        observation_store, encrypt_to_analyzer,
        std::make_unique<lib::clearcut::ClearcutUploader>(cfg->clearcut_endpoint,
                                                          std::move(cfg->http_client)),
        nullptr, cfg->clearcut_max_retries, cfg->api_key);

    for (int i = 0; i < cfg->encrypt_to_shufflers.size(); i++) {
      shipping_manager->AddClearcutDestination(
          cfg->encrypt_to_shufflers[i].get(),
          system_data::ConfigurationData(cfg->environments[i]).GetLogSourceId());
    }

    return std::move(shipping_manager);
  }
}

}  // namespace

CobaltCore::CobaltCore(CobaltConfig cfg)
    : system_data_(cfg.product_name, cfg.board_name_suggestion, cfg.release_stage, cfg.version),
      observation_store_(NewObservationStore(cfg)),
      encrypt_to_analyzer_(GetEncryptToAnalyzer(&cfg)),
      shipping_manager_(
          NewShippingManager(&cfg, observation_store_.get(), encrypt_to_analyzer_.get())),
      encrypt_to_shufflers_(std::move(cfg.encrypt_to_shufflers)),
      logger_encoder_(cfg.client_secret, &system_data_),
      observation_writer_(observation_store_.get(), shipping_manager_.get(),
                          encrypt_to_analyzer_.get()),
      event_aggregator_manager_(cfg, &logger_encoder_, &observation_writer_),
      undated_event_manager_(new logger::UndatedEventManager(
          &logger_encoder_, event_aggregator_manager_.GetEventAggregator(), &observation_writer_,
          &system_data_)),
      validated_clock_(std::move(cfg.validated_clock)) {}

std::unique_ptr<logger::Logger> CobaltCore::MakeLogger(
    std::unique_ptr<logger::ProjectContext> project_context,
    logger::LoggerInterface *internal_logger) {
  if (undated_event_manager_) {
    return std::make_unique<logger::Logger>(
        std::move(project_context), &logger_encoder_,
        event_aggregator_manager_.GetEventAggregator(), &observation_writer_, &system_data_,
        validated_clock_.get(), undated_event_manager_, internal_logger);
  } else {
    return std::make_unique<logger::Logger>(std::move(project_context), &logger_encoder_,
                                            event_aggregator_manager_.GetEventAggregator(),
                                            &observation_writer_, &system_data_, internal_logger);
  }
}

void CobaltCore::ResetInternalMetrics(logger::LoggerInterface *internal_logger) {
  observation_store_->ResetInternalMetrics(internal_logger);
  shipping_manager_->ResetInternalMetrics(internal_logger);
}

void CobaltCore::FlushUndatedEventManager(util::SystemClockInterface *system_clock,
                                          logger::LoggerInterface *internal_logger) {
  if (undated_event_manager_) {
    undated_event_manager_->Flush(system_clock, internal_logger);
    undated_event_manager_.reset();
  }
}

}  // namespace cobalt::core
