// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_

#include <string>

#include "src/public/lib/util/status.h"
#include "src/public/lib/util/status_codes.h"

namespace cobalt::util {

class [[nodiscard]] StatusBuilder {
 public:
  enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    NO_LOGGING,
  };

  explicit StatusBuilder() = default;
  ~StatusBuilder() = default;

  // Create a StatusBuilder based on |original_status|. Used to add extra contextual information to
  // the status.
  explicit StatusBuilder(const Status& original_status);

  // Create a StatusBuilder for a given |status_code|.
  explicit StatusBuilder(StatusCode status_code);

  // Create a StatusBuilder for a given |status_code| with an |initial message|.
  StatusBuilder(StatusCode status_code, const std::string& initial_message);

  // Make StatusBuilder move-only.
  StatusBuilder(const StatusBuilder& sb) = delete;
  StatusBuilder& operator=(const StatusBuilder& sb) = delete;
  StatusBuilder(StatusBuilder&&) = default;
  StatusBuilder& operator=(StatusBuilder&&) = default;

  // Implicit conversion to Status.
  operator Status() &&;  // NOLINT: Builder converts implicitly.

  StatusBuilder& SetCode(StatusCode status_code) &;
  [[nodiscard]] StatusBuilder&& SetCode(StatusCode status_code) &&;

  StatusBuilder& Log(LogLevel level) & {
    log_level_ = level;
    return *this;
  }
  [[nodiscard]] StatusBuilder&& Log(LogLevel level) && { return std::move(Log(level)); };
  StatusBuilder& LogError() & { return Log(LogLevel::ERROR); }
  [[nodiscard]] StatusBuilder&& LogError() && { return std::move(LogError()); }
  StatusBuilder& LogWarning() & { return Log(LogLevel::WARNING); }
  [[nodiscard]] StatusBuilder&& LogWarning() && { return std::move(LogWarning()); }
  StatusBuilder& LogInfo() & { return Log(LogLevel::INFO); }
  [[nodiscard]] StatusBuilder&& LogInfo() && { return std::move(LogInfo()); }

  // WithContext can be used to easily add contextual information to a Status
  // while maintaining the error_code, and error_message.
  //
  // Example:
  //   util::Status result = DoSomething();
  //   if (!status.ok()) {
  //     // This will add 'Metric=<metric_id>' to the error_details string.
  //     return result.WithContext("Metric", metric_id);
  //   }
  template <typename V>
  inline StatusBuilder& WithContext(const std::string& key, const V& value) & {
    if (!streams_) {
      return *this;
    }
    // Check if stream is empty.
    if (streams_->error_details.tellp() != std::streampos(0)) {
      streams_->error_details << ", ";
    }
    streams_->error_details << key << "=" << value;
    return *this;
  }
  template <typename V>
  inline StatusBuilder&& WithContext(const std::string& key, const V& value) && {
    WithContext(key, value);
    return std::move(*this);
  }

  // Stream operators to append to the error_message.
  template <typename V>
  inline StatusBuilder& operator<<(const V& value) & {
    if (!streams_) {
      return *this;
    }
    streams_->error_message << value;
    return *this;
  }

  template <typename V>
  [[nodiscard]] inline StatusBuilder&& operator<<(const V& value) && {
    return std::move(operator<<(value));
  }

 private:
  Status CreateStatusAndMaybeLog() &&;

  StatusCode code_ = StatusCode::OK;
  LogLevel log_level_ = LogLevel::NO_LOGGING;

  struct Streams {
    Streams() = default;

    std::stringstream error_message;
    std::stringstream error_details;
  };
  // The output streams or only present for non-ok statuses.
  std::optional<Streams> streams_ = std::nullopt;
};

inline StatusBuilder::operator Status() && { return std::move(*this).CreateStatusAndMaybeLog(); }

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
