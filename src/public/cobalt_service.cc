// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/public/cobalt_service.h"

#include <memory>

#include "src/lib/clearcut/http_client.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/logger/project_context.h"
#include "src/observation_store/file_observation_store.h"
#include "src/observation_store/memory_observation_store.h"
#include "src/observation_store/observation_store.h"
#include "src/uploader/shipping_manager.h"
#include "third_party/cobalt/src/lib/util/encrypted_message_util.h"

namespace cobalt {

namespace {

std::unique_ptr<observation_store::ObservationStore> NewObservationStore(const CobaltConfig &cfg,
                                                                         util::FileSystem *fs) {
  if (cfg.use_memory_observation_store) {
    return std::make_unique<observation_store::MemoryObservationStore>(
        cfg.max_bytes_per_event, cfg.max_bytes_per_envelope, cfg.max_bytes_total);
  }
  return std::make_unique<observation_store::FileObservationStore>(
      cfg.max_bytes_per_event, cfg.max_bytes_per_envelope, cfg.max_bytes_total, fs,
      cfg.observation_store_directory, "V1 FileObservationStore");
}

std::unique_ptr<util::EncryptedMessageMaker> GetEncryptToAnalyzer(CobaltConfig *cfg) {
  if (cfg->IsLocal()) {
    return util::EncryptedMessageMaker::MakeUnencrypted();
  }
  if (cfg->analyzer_encryption_key) {
    return util::EncryptedMessageMaker::MakeForObservations(*cfg->analyzer_encryption_key)
        .ConsumeValueOrDie();
  } else {
    return util::EncryptedMessageMaker::MakeUnencrypted();
  }
}

std::vector<std::unique_ptr<util::EncryptedMessageMaker>> GetEncryptToShufflers(
    const std::vector<TargetPipeline> &pipelines) {
  std::vector<std::unique_ptr<util::EncryptedMessageMaker>> retval;

  for (const auto &pipeline : pipelines) {
    if (pipeline.shuffler_encryption_key) {
      retval.emplace_back(
          util::EncryptedMessageMaker::MakeForEnvelopes(*pipeline.shuffler_encryption_key)
              .ConsumeValueOrDie());
    } else {
      retval.emplace_back(util::EncryptedMessageMaker::MakeUnencrypted());
    }
  }

  return retval;
}

std::unique_ptr<uploader::ShippingManager> NewShippingManager(
    CobaltConfig *cfg, util::FileSystem *fs, observation_store::ObservationStore *observation_store,
    util::EncryptedMessageMaker *encrypt_to_analyzer,
    const std::vector<std::unique_ptr<util::EncryptedMessageMaker>> &encrypt_to_shufflers) {
  if (cfg->IsLocal()) {
    CHECK(cfg->pipelines.size() == 1)
        << "Only one backend environment is supported if one is LOCAL.";
    return std::make_unique<uploader::LocalShippingManager>(observation_store,
                                                            cfg->local_shipping_manager_path, fs);
  }
  auto shipping_manager = std::make_unique<uploader::ClearcutV1ShippingManager>(
      uploader::UploadScheduler(cfg->target_interval, cfg->min_interval, cfg->initial_interval),
      observation_store, encrypt_to_analyzer,
      std::make_unique<lib::clearcut::ClearcutUploader>(cfg->clearcut_endpoint,
                                                        std::move(cfg->http_client)),
      nullptr, cfg->clearcut_max_retries, cfg->api_key);

  for (int i = 0; i < cfg->pipelines.size(); i++) {
    shipping_manager->AddClearcutDestination(
        encrypt_to_shufflers[i].get(),
        system_data::ConfigurationData(cfg->pipelines[i].environment).GetLogSourceId());
  }

  return std::move(shipping_manager);
}

}  // namespace

CobaltService::CobaltService(CobaltConfig cfg)
    : fs_(std::move(cfg.file_system)),
      system_data_(cfg.product_name, cfg.board_name_suggestion, cfg.release_stage, cfg.version),
      observation_store_(NewObservationStore(cfg, fs_.get())),
      encrypt_to_analyzer_(GetEncryptToAnalyzer(&cfg)),
      encrypt_to_shufflers_(GetEncryptToShufflers(cfg.pipelines)),
      shipping_manager_(NewShippingManager(&cfg, fs_.get(), observation_store_.get(),
                                           encrypt_to_analyzer_.get(), encrypt_to_shufflers_)),
      logger_encoder_(cfg.client_secret, &system_data_),
      observation_writer_(observation_store_.get(), shipping_manager_.get(),
                          encrypt_to_analyzer_.get()),
      event_aggregator_manager_(cfg, fs_.get(), &logger_encoder_, &observation_writer_),
      undated_event_manager_(new logger::UndatedEventManager(
          &logger_encoder_, event_aggregator_manager_.GetEventAggregator(), &observation_writer_,
          &system_data_)),
      validated_clock_(cfg.validated_clock),
      internal_logger_(NewLogger(std::move(cfg.internal_logger_project_context))) {
  shipping_manager_->Start();
}

std::unique_ptr<logger::Logger> CobaltService::NewLogger(
    std::unique_ptr<logger::ProjectContext> project_context) {
  if (undated_event_manager_) {
    return std::make_unique<logger::Logger>(
        std::move(project_context), &logger_encoder_,
        event_aggregator_manager_.GetEventAggregator(), &observation_writer_, &system_data_,
        validated_clock_.get(), undated_event_manager_, internal_logger_.get());
  }
  return std::make_unique<logger::Logger>(
      std::move(project_context), &logger_encoder_, event_aggregator_manager_.GetEventAggregator(),
      &observation_writer_, &system_data_, internal_logger_.get());
}

void CobaltService::SystemClockIsAccurate(std::unique_ptr<util::SystemClockInterface> system_clock,
                                          bool start_event_aggregator_worker) {
  if (undated_event_manager_) {
    undated_event_manager_->Flush(system_clock.get(), internal_logger_.get());
    undated_event_manager_.reset();
  }

  if (start_event_aggregator_worker) {
    event_aggregator_manager_.Start(std::move(system_clock));
  }
}

}  // namespace cobalt
