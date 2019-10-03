// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/core/cobalt_core.h"

#include "src/observation_store/file_observation_store.h"
#include "src/observation_store/observation_store.h"
#include "src/uploader/shipping_manager.h"
#include "third_party/clearcut/http_client.h"

constexpr char kClearcutEndpoint[] = "https://play.googleapis.com/staging/log";

namespace cobalt::core {

CobaltCore::CobaltCore(system_data::SystemData::Config system_data,
                       observation_store::ObservationStore::Config observation_store,
                       const std::function<std::unique_ptr<util::FileSystem>()> &make_file_system,
                       const std::string &analyzer_public_key,
                       const std::vector<CobaltCore::LogSource> &log_sources,
                       uploader::UploadScheduler::Config upload_scheduler,
                       std::unique_ptr<clearcut::HTTPClient> http_client,
                       logger::EventAggregator::Config event_aggregator)
    : system_data_(std::move(system_data)),
      observation_store_(new observation_store::FileObservationStore(std::move(observation_store),
                                                                     make_file_system())),
      encrypt_to_analyzer_(
          util::EncryptedMessageMaker::MakeForObservations(analyzer_public_key).ValueOrDie()),
      shipping_manager_(
          uploader::UploadScheduler(upload_scheduler), observation_store_.get(),
          std::make_unique<clearcut::ClearcutUploader>(kClearcutEndpoint, std::move(http_client))),
      logger_encoder_(getClientSecret(), &system_data_),
      observation_writer_(observation_store_.get(), &shipping_manager_, encrypt_to_analyzer_.get()),
      event_aggregator_(event_aggregator, make_file_system, &logger_encoder_,
                        &observation_writer_) {
  for (const auto &log_source : log_sources) {
    auto encrypt_to_shuffler =
        util::EncryptedMessageMaker::MakeForEnvelopes(log_source.public_key).ValueOrDie();
    shipping_manager_.AddClearcutDestination(encrypt_to_shuffler.get(), log_source.id);
    encrypt_to_shufflers_.emplace_back(std::move(encrypt_to_shuffler));
  }
}

}  // namespace cobalt::core
