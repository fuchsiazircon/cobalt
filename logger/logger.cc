// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>

#include "./observation.pb.h"
#include "encoder/encoder.h"
#include "encoder/observation_store.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStore;
using encoder::SystemDataInterface;
using event_store::EventStore;

namespace logger {

Logger::Logger(ClientSecret client_secret, EventStore* event_store,
               ObservationStore* observation_store,
               const ProjectProfile* project,
               const SystemDataInterface* system_data)
    : client_secret_(std::move(client_secret)),
      event_store_(event_store),
      observation_store_(observation_store),
      project_(project_),
      system_data_(system_data) {}

Status Logger::LogEvent(const std::string& metric_name,
                        uint32_t event_type_index) {
  return kOK;
}

}  // namespace logger
}  // namespace cobalt
