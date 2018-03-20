// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/validation/util/statusor.h"
#include "glog/logging.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace config {
namespace validation {
namespace util {
namespace internal_statusor {

using grpc::Status;

void Helper::HandleInvalidStatusCtorArg(Status* status) {
  const char* kMessage =
      "An OK status is not a valid constructor argument to StatusOr<T>";
  LOG(ERROR) << kMessage;
  // Fall back to grpc::StatusCode::INTERNAL.
  *status = grpc::Status(grpc::StatusCode::INTERNAL, kMessage);
}

void Helper::Crash(const Status& status) {
  LOG(FATAL) << "Attempting to fetch value instead of handling error "
             << status.error_message();
}

}  // namespace internal_statusor
}  // namespace util
}  // namespace validation
}  // namespace config
}  // namespace cobalt
