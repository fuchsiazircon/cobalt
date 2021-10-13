// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PUBLIC_LIB_UTIL_STATUS_H_
#define COBALT_SRC_PUBLIC_LIB_UTIL_STATUS_H_

#include <ostream>
#include <sstream>
#include <string>

#include "src/public/lib/status_codes.h"

namespace cobalt {

class Status {
 public:
  Status() = default;

  Status(StatusCode code, std::string error_message)
      : code_(code), error_message_(std::move(error_message)) {}

  Status(StatusCode code, std::string error_message, std::string error_details)
      : code_(code),
        error_message_(std::move(error_message)),
        error_details_(std::move(error_details)) {}

  // WithContext can be used to easily add contextual information to a Status
  // while maintaining the error_code, and error_message.
  //
  // Example:
  //   Status result = DoSomething();
  //   if (!status.ok()) {
  //     // This will add 'Metric=<metric_id>' to the error_details string.
  //     return result.WithContext("Metric", metric_id);
  //   }
  template <typename V>
  Status WithContext(const std::string &key, V value) {
    std::stringstream error_details;
    error_details << key << "=" << value;
    if (!this->error_details_.empty()) {
      error_details << ", " << this->error_details_;
    }
    return Status(this->code_, this->error_message_, error_details.str());
  }

  // ToString converts the Status to a human-readable string.
  [[nodiscard]] inline std::string ToString() const;

  [[nodiscard]] StatusCode error_code() const { return code_; }
  [[nodiscard]] std::string error_message() const { return error_message_; }
  [[nodiscard]] std::string error_details() const { return error_details_; }

  [[nodiscard]] bool ok() const { return code_ == StatusCode::OK; }

  // Ignores any errors. This method does nothing except potentially suppress
  // complaints from any tools that are checking that errors are not dropped on
  // the floor.
  void IgnoreError() {}

  inline static Status OkStatus() { return Status(); }

  // Creates a `Status` object with the `StatusCode::CANCELLED` error code and
  // an empty message. It is provided only for efficiency, given that
  // message-less kCancelled errors are common in the infrastructure.
  inline static Status CancelledError() { return Status(StatusCode::CANCELLED, ""); }

 private:
  StatusCode code_ = StatusCode::OK;
  std::string error_message_;
  std::string error_details_;
};

// Implementation of the steam operator for printing StatusCodes.
std::ostream &operator<<(std::ostream &os, const Status &status);

}  // namespace cobalt

#endif  // COBALT_SRC_PUBLIC_LIB_UTIL_STATUS_H_
