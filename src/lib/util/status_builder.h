// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_

#include <string>

#include "src/public/lib/util/status.h"
#include "src/public/lib/util/status_codes.h"

namespace cobalt::util {

// SourceLocation is used to track where the method is called to support logging status from
// StatusBuilder
class SourceLocation {
  // Used to ban passing in explicit arguments to SourceLocation::current()
  struct PrivateTag {
   private:
    explicit PrivateTag() = default;
    friend class SourceLocation;
  };

 public:
  SourceLocation() = default;

  static constexpr SourceLocation current(PrivateTag tag = PrivateTag{},
                                          std::uint32_t line = __builtin_LINE(),
                                          const char* file_name = __builtin_FILE()) {
    return SourceLocation(line, file_name);
  }

  [[nodiscard]] constexpr std::uint32_t line() const { return line_; }
  [[nodiscard]] constexpr const char* file_name() const { return file_name_; }

 private:
  constexpr SourceLocation(std::uint32_t line, const char* file_name)
      : line_(line), file_name_(file_name) {}

  std::uint32_t line_ = 0;
  const char* file_name_ = nullptr;
};

class [[nodiscard]] StatusBuilder {
 public:
  explicit StatusBuilder() = default;
  ~StatusBuilder() = default;

  // Create a StatusBuilder based on |original_status|. Used to add extra contextual information to
  // the status.
  explicit StatusBuilder(const Status& original_status,
                         SourceLocation location = SourceLocation::current());

  // Create a StatusBuilder for a given |status_code|.
  explicit StatusBuilder(StatusCode status_code,
                         SourceLocation location = SourceLocation::current());

  // Create a StatusBuilder for a given |status_code| with an |initial message|.
  StatusBuilder(StatusCode status_code, const std::string& initial_message,
                SourceLocation = SourceLocation::current());

  // Make StatusBuilder move-only.
  StatusBuilder(const StatusBuilder& sb) = delete;
  StatusBuilder& operator=(const StatusBuilder& sb) = delete;
  StatusBuilder(StatusBuilder&&) = default;
  StatusBuilder& operator=(StatusBuilder&&) = default;

  // Implicit conversion to Status.
  operator Status() &&;  // NOLINT: Builder converts implicitly.

  StatusBuilder& SetCode(StatusCode status_code) &;
  // "Owned" (rvalue) version of SetCode that doesn't convert StatusBuilder into a reference
  // (lvalue)
  [[nodiscard]] StatusBuilder&& SetCode(StatusCode status_code) &&;

  // LogLevel is used to denote where the status should be logged on construction.
  enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    NO_LOGGING,
  };

  // These methods define where the status should be logged on construction. If
  // none of these methods are called, or |LogLevel::NO_LOGGING| is provided to
  // the |Log| method, nothing will be logged when the |StatusBuilder| is
  // converted into a |Status|.
  StatusBuilder& Log(LogLevel level) & {
    log_level_ = level;
    return *this;
  }
  // "Owned" (rvalue) version of Log that does not convert StatusBuilder to a reference (lvalue)
  [[nodiscard]] StatusBuilder&& Log(LogLevel level) && { return std::move(Log(level)); };

  // When the |Status| object is created, send it to LOG(ERROR).
  StatusBuilder& LogError() & { return Log(LogLevel::ERROR); }
  // "Owned" (rvalue) version of LogError that does not convert StatusBuilder to a reference
  // (lvalue)
  [[nodiscard]] StatusBuilder&& LogError() && { return std::move(LogError()); }

  // When the |Status| object is created, send it to LOG(WARNING)
  StatusBuilder& LogWarning() & { return Log(LogLevel::WARNING); }
  // "Owned" (rvalue) version of LogWarning that does not convert StatusBuilder to a reference
  // (lvalue)
  [[nodiscard]] StatusBuilder&& LogWarning() && { return std::move(LogWarning()); }

  // When the |Status| object is created, send it to LOG(INFO)
  StatusBuilder& LogInfo() & { return Log(LogLevel::INFO); }
  // "Owned" (rvalue) version of LogInfo that does not convert StatusBuilder to a reference (lvalue)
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
  // "Owned" (rvalue) version of WithContext that doesn't convert the StatusBuilder into a reference
  // (lvalue).
  template <typename V>
  inline StatusBuilder&& WithContext(const std::string& key, const V& value) && {
    return std::move(WithContext(key, value));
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

  // "Owned" (rvalue) version of the operator<< that doesn't convert the StatusBuilder into a
  // reference (lvalue).
  template <typename V>
  [[nodiscard]] inline StatusBuilder&& operator<<(const V& value) && {
    return std::move(operator<<(value));
  }

 private:
  // Converts the |StatusBuilder| into a |Status| object.
  Status CreateStatus() &&;

  SourceLocation location_;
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

inline StatusBuilder::operator Status() && { return std::move(*this).CreateStatus(); }

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
