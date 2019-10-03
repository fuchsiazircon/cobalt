// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_CORE_COBALT_CORE_H_
#define COBALT_SRC_CORE_COBALT_CORE_H_

#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/local_aggregation/event_aggregator.h"
#include "src/logger/observation_writer.h"
#include "src/logger/undated_event_manager.h"
#include "src/observation_store/observation_store.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/system_data.h"
#include "src/uploader/shipping_manager.h"
#include "src/uploader/upload_scheduler.h"

namespace cobalt::core {

class CobaltCore {
 public:
  struct LogSource {
    int32_t id;
    std::string public_key;
  };

  CobaltCore(system_data::SystemData::Config system_data,
             observation_store::ObservationStore::Config observation_store,
             const std::function<std::unique_ptr<util::FileSystem>()> &make_file_system,
             const std::string &analyzer_public_key, const std::vector<LogSource> &log_sources,
             uploader::UploadScheduler::Config upload_scheduler,
             std::unique_ptr<clearcut::HTTPClient> http_client,
             logger::EventAggregator::Config event_aggregator);

 private:
  static system_data::ClientSecret getClientSecret() {
    // TODO(rudominer): Generate a client secret only once, store it persistently and reuse it in
    // future instances.
    return system_data::ClientSecret::GenerateNewSecret();
  }

  system_data::SystemData system_data_;
  std::unique_ptr<observation_store::ObservationStore> observation_store_;
  std::unique_ptr<util::EncryptedMessageMaker> encrypt_to_analyzer_;
  std::vector<std::unique_ptr<util::EncryptedMessageMaker>> encrypt_to_shufflers_;
  uploader::ClearcutV1ShippingManager shipping_manager_;
  logger::Encoder logger_encoder_;
  logger::ObservationWriter observation_writer_;
  local_aggregation::EventAggregator event_aggregator_;
  std::shared_ptr<logger::UndatedEventManager> undated_event_manager_;
};

}  // namespace cobalt::core

#endif
