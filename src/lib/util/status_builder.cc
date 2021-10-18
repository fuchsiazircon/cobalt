
// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#include "src/lib/util/status_builder.h"

#include "src/lib/util/status.h"
#include "src/lib/util/status_codes.h"
#include "src/logging.h"

namespace cobalt::util {

StatusBuilder::StatusBuilder(const Status& original_status, util::SourceLocation location)
    : location_(location) {
  SetCode(original_status.error_code());
  error_message_ << original_status.error_message();
  error_details_ << original_status.error_details();
}

StatusBuilder::StatusBuilder(StatusCode status_code, util::SourceLocation location)
    : location_(location) {
  SetCode(status_code);
}

StatusBuilder::StatusBuilder(StatusCode status_code, const std::string& initial_message,
                             util::SourceLocation location)
    : location_(location) {
  SetCode(status_code);
  error_message_ << initial_message;
};

Status StatusBuilder::CreateStatus() && {
  if (code_ == StatusCode::OK) {
    return Status::OK;
  }

  util::Status result = util::Status(code_, error_message_.str(), error_details_.str());

  switch (log_level_) {
    case LogLevel::ERROR:
#ifdef TQ_COBALT_USE_ABSL_LOG
      LOG(ERROR).AtLocation(location_) << result;
#else
      LOG_AT_LOC(location_, ERROR) << result;
#endif
      break;
    case LogLevel::WARNING:
#ifdef TQ_COBALT_USE_ABSL_LOG
      LOG(WARNING).AtLocation(location_) << result;
#else
      LOG_AT_LOC(location_, WARNING) << result;
#endif
      break;
    case LogLevel::INFO:
#ifdef TQ_COBALT_USE_ABSL_LOG
      LOG(WARNING).AtLocation(location_) << result;
#else
      LOG_AT_LOC(location_, INFO) << result;
#endif
      break;
    default:
      // No logging
      break;
  }

  return result;
}

}  // namespace cobalt::util
