// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>

#include "./observation.pb.h"
#include "encoder/encoder.h";
#include "encoder/observation_store.h";
#include "event_store/event_store.h";
#include "logger/project_profile.h";

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStore;
using encoder::SystemDataInterface;
using event_store::EventStore;

namespace logger {

Status Logger::LogEvent(const std::string& metric_name,
                        uint32_t event_type_index) {}

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_LOGGER_H_
