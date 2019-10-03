// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/core/cobalt_core.h"

#include "src/lib/clearcut/http_client.h"
#include "src/lib/util/clock.h"
#include "src/logger/project_context.h"
#include "src/observation_store/file_observation_store.h"
#include "src/observation_store/observation_store.h"
#include "src/uploader/shipping_manager.h"

constexpr char kClearcutEndpoint[] = "https://play.googleapis.com/staging/log";

namespace cobalt::core {

CobaltCore::CobaltCore(system_data::SystemData::Config system_data,
                       observation_store::ObservationStore::Config observation_store,
                       const std::function<std::unique_ptr<util::FileSystem>()> &make_file_system,
                       std::unique_ptr<util::EncryptedMessageMaker> encrypt_to_analyzer,
                       std::vector<CobaltCore::LogSource> log_sources,
                       uploader::UploadScheduler::Config upload_scheduler,
                       std::unique_ptr<lib::clearcut::HTTPClient> http_client,
                       local_aggregation::EventAggregatorManager::Config event_aggregator_mgr,
                       std::unique_ptr<util::ValidatedClockInterface> validated_clock)
    : system_data_(std::move(system_data)),
      observation_store_(new observation_store::FileObservationStore(std::move(observation_store),
                                                                     make_file_system())),
      encrypt_to_analyzer_(std::move(encrypt_to_analyzer)),
      shipping_manager_(uploader::UploadScheduler(upload_scheduler), observation_store_.get(),
                        std::make_unique<lib::clearcut::ClearcutUploader>(kClearcutEndpoint,
                                                                          std::move(http_client))),
      logger_encoder_(getClientSecret(), &system_data_),
      observation_writer_(observation_store_.get(), &shipping_manager_, encrypt_to_analyzer_.get()),
      event_aggregator_manager_(std::move(event_aggregator_mgr), &logger_encoder_,
                                &observation_writer_, make_file_system),
      undated_event_manager_(new logger::UndatedEventManager(
          &logger_encoder_, event_aggregator_manager_.GetEventAggregator(), &observation_writer_,
          &system_data_)),
      validated_clock_(std::move(validated_clock)) {
  for (auto &log_source : log_sources) {
    shipping_manager_.AddClearcutDestination(log_source.encrypter.get(), log_source.id);
    encrypt_to_shufflers_.emplace_back(std::move(log_source.encrypter));
  }
}

std::unique_ptr<logger::Logger> CobaltCore::MakeLogger(
    std::unique_ptr<logger::ProjectContext> project_context) {
  return std::make_unique<logger::Logger>(
      std::move(project_context), &logger_encoder_, event_aggregator_manager_.GetEventAggregator(),
      &observation_writer_, &system_data_, validated_clock_.get(), undated_event_manager_);
}

}  // namespace cobalt::core
