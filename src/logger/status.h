// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_STATUS_H_
#define COBALT_SRC_LOGGER_STATUS_H_

#include "src/lib/util/status.h"
namespace cobalt {
namespace logger {

// Status codes returned by various methods in the logger package.
enum Status {
  // Success.
  kOK = 0,

  // Invalid arguments.
  kInvalidArguments = 1,

  // The Cobalt config is invalid.
  kInvalidConfig = 2,

  // The size of the provided data is too large.
  kTooBig = 3,

  // The repository being written to is full.
  kFull = 4,

  // Other error.
  kOther = 5
};

Status StatusFromUtilStatus(util::Status s) {
  switch (s.error_code()) {
    case util::StatusCode::OK:
      return kOK;
    case util::StatusCode::INVALID_ARGUMENT:
      return kInvalidArguments;
    case util::StatusCode::RESOURCE_EXHAUSTED:
      return kFull;
    case util::StatusCode::OUT_OF_RANGE:
      return kInvalidConfig;
    case util::StatusCode::CANCELLED:
    case util::StatusCode::UNKNOWN:
    case util::StatusCode::DEADLINE_EXCEEDED:
    case util::StatusCode::NOT_FOUND:
    case util::StatusCode::ALREADY_EXISTS:
    case util::StatusCode::PERMISSION_DENIED:
    case util::StatusCode::FAILED_PRECONDITION:
    case util::StatusCode::ABORTED:
    case util::StatusCode::UNIMPLEMENTED:
    case util::StatusCode::INTERNAL:
    case util::StatusCode::UNAVAILABLE:
    case util::StatusCode::DATA_LOSS:
    case util::StatusCode::UNAUTHENTICATED:
    default:
      return kOther;
  }
}

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_SRC_LOGGER_STATUS_H_
