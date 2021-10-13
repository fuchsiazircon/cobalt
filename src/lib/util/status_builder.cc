
// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#include "src/lib/util/status_builder.h"

#include "src/logging.h"
#include "src/public/lib/util/status.h"
#include "src/public/lib/util/status_codes.h"

namespace cobalt::util {

StatusBuilder::StatusBuilder(const Status& original_status, SourceLocation location)
    : location_(location) {
  SetCode(original_status.error_code());
  if (streams_) {
    streams_->error_message << original_status.error_message();
    streams_->error_details << original_status.error_details();
  }
}

StatusBuilder::StatusBuilder(StatusCode status_code, SourceLocation location)
    : location_(location) {
  SetCode(status_code);
}

StatusBuilder::StatusBuilder(StatusCode status_code, const std::string& initial_message,
                             SourceLocation location)
    : location_(location) {
  SetCode(status_code);
  if (streams_) {
    streams_->error_message << initial_message;
  }
};

Status StatusBuilder::CreateStatus() && {
  if (!streams_) {
    return Status::OK;
  }

  util::Status result =
      util::Status(code_, streams_->error_message.str(), streams_->error_details.str());

  switch (log_level_) {
    case LogLevel::ERROR:
      LOG_AT_POS(location_.file_name(), location_.line(), ERROR) << result;
      break;
    case LogLevel::WARNING:
      LOG_AT_POS(location_.file_name(), location_.line(), WARNING) << result;
      break;
    case LogLevel::INFO:
      LOG_AT_POS(location_.file_name(), location_.line(), INFO) << result;
      break;
    default:
      // No logging
      break;
  }

  return result;
}

inline StatusBuilder& StatusBuilder::SetCode(StatusCode status_code) & {
  if (status_code == StatusCode::OK) {
    code_ = status_code;
    streams_ = std::nullopt;
  } else {
    code_ = status_code;
    if (!streams_) {
      streams_ = Streams{};
    }
  }

  return *this;
}

inline StatusBuilder&& StatusBuilder::SetCode(StatusCode status_code) && {
  return std::move(SetCode(status_code));
}

}  // namespace cobalt::util
