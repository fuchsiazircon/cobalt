// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_

#include <string>

#include "src/pb/event.pb.h"
#include "src/public/lib/util/status.h"
#include "src/public/lib/util/status_codes.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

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
  SourceLocation() = delete;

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

  std::uint32_t line_;
  const char* file_name_;
};

template <typename T>
class ContextFormatter {
  virtual std::string default_key() = 0;
  virtual void write_value(std::ostream& stream) = 0;
};

class [[nodiscard]] StatusBuilder {
 public:
  explicit StatusBuilder() = delete;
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
                SourceLocation location = SourceLocation::current());

  // Make StatusBuilder move-only.
  StatusBuilder(const StatusBuilder& sb) = delete;
  StatusBuilder& operator=(const StatusBuilder& sb) = delete;
  StatusBuilder(StatusBuilder&&) = default;
  StatusBuilder& operator=(StatusBuilder&&) = default;

  // Implicit conversion to Status.
  operator Status() &&;  // NOLINT: Builder converts implicitly.

  StatusBuilder& SetCode(StatusCode status_code) & {
    code_ = status_code;
    return *this;
  }
  // "Owned" (rvalue) version of SetCode that doesn}'t convert StatusBuilder into a reference
  // (lvalue)
  [[nodiscard]] StatusBuilder&& SetCode(StatusCode status_code) && {
    return std::move(SetCode(status_code));
  }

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

  template <typename T>
  using HasContextFormatter =
      typename std::enable_if<!std::is_abstract<ContextFormatter<T>>::value>::type;

  // WithContext can be used to easily add contextual information to a Status
  // while maintaining the error_code, and error_message.
  //
  // Example:
  //   util::Status result = DoSomething();
  //   if (!status.ok()) {
  //     // This will add 'Metric=<metric_id>' to the error_details string.
  //     return util::StatusBuilder(result).WithContext("Metric", metric_id);
  //   }
  template <typename V>
  inline StatusBuilder& WithContext(const std::string& key, const V& value) & {
    // Check if stream is empty.
    if (error_details_.tellp() != std::streampos(0)) {
      error_details_ << ", ";
    }
    error_details_ << key << "=";
    if constexpr (std::is_abstract<ContextFormatter<V>>::value) {
      error_details_ << value;
    } else {
      ContextFormatter<V>(value).write_value(error_details_);
    }
    return *this;
  }
  // "Owned" (rvalue) version of WithContext that doesn't convert the StatusBuilder into a reference
  // (lvalue).
  template <typename V>
  inline StatusBuilder&& WithContext(const std::string& key, const V& value) && {
    return std::move(WithContext(key, value));
  }

  // Single argument version of WithContext for types where there is a ContextFormatter defined.
  template <typename T, typename = HasContextFormatter<T>>
  inline StatusBuilder& WithContext(const T& v) & {
    ContextFormatter<T> f(v);
    if (error_details_.tellp() != std::streampos(0)) {
      error_details_ << ", ";
    }
    error_details_ << f.default_key() << "=";
    f.write_value(error_details_);
    return *this;
  }
  // "Owned" (rvalue) version of the above method that doesn't convert StatusBuilder into reference
  // (lvalue).
  template <typename T, typename = HasContextFormatter<T>>
  inline StatusBuilder&& WithContext(const T& v) && {
    return std::move(WithContext(v));
  }

  // Variadic version of WithContext where each argument has a ContextFormatter.
  template <typename T, typename = HasContextFormatter<T>, typename... ContextValues>
  inline StatusBuilder& WithContext(const T& v, ContextValues... args) & {
    WithContext(v);
    return WithContext(args...);
  }
  // "Owned" (rvalue) version of the above method that doesn't convert StatusBuilder into reference
  // (lvalue).
  template <typename T, typename = HasContextFormatter<T>, typename... ContextValues>
  inline StatusBuilder&& WithContext(const T& v, ContextValues... args) && {
    return std::move(WithContext(v, args...));
  }

  // AppendMsg appends the value to the error_message;
  template <typename V>
  inline StatusBuilder& AppendMsg(const V& value) & {
    error_message_ << value;
    return *this;
  }

  // "Owned" (rvalue) version of AppendMsg that doesn't convert the StatusBuilder into a reference
  // (lvalue).
  template <typename V>
  [[nodiscard]] inline StatusBuilder&& AppendMsg(const V& value) && {
    return std::move(AppendMsg(value));
  }

 private:
  // Converts the |StatusBuilder| into a |Status| object.
  Status CreateStatus() &&;

  SourceLocation location_;
  StatusCode code_ = StatusCode::OK;
  LogLevel log_level_ = LogLevel::NO_LOGGING;
  std::stringstream error_message_;
  std::stringstream error_details_;
};

inline StatusBuilder::operator Status() && { return std::move(*this).CreateStatus(); }

template <>
class ContextFormatter<ReportDefinition> {
 public:
  explicit ContextFormatter(const ReportDefinition& v) : v_(v) {}
  inline static std::string default_key() { return "Report"; }
  inline void write_value(std::ostream& stream) { stream << v_.report_name(); }

 private:
  const ReportDefinition& v_;
};

template <>
class ContextFormatter<MetricDefinition> {
 public:
  explicit ContextFormatter(const MetricDefinition& v) : v_(v) {}
  static std::string default_key() { return "Metric"; }
  void write_value(std::ostream& stream) { stream << v_.metric_name(); }

 private:
  const MetricDefinition& v_;
};

#define PB_ENUM_FORMATTER(ty)                                           \
  template <>                                                           \
  class ContextFormatter<ty> {                                          \
   public:                                                              \
    explicit ContextFormatter(const ty& v) : v_(v) {}                   \
    static std::string default_key() { return #ty; }                    \
    void write_value(std::ostream& stream) { stream << ty##_Name(v_); } \
                                                                        \
   private:                                                             \
    const ty& v_;                                                       \
  }

PB_ENUM_FORMATTER(ReportDefinition::ReportType);
PB_ENUM_FORMATTER(ReportDefinition::OnDeviceAggregationType);

#undef PB_ENUM_FORMATTER

template <>
class ContextFormatter<Event::TypeCase> {
 public:
  explicit ContextFormatter(const Event::TypeCase& v) : v_(v) {}
  static std::string default_key() { return "Event::TypeCase"; }
  std::string v() {
    switch (v_) {
      case Event::kEventOccurredEvent:
        return "EVENT_OCCURRED";
      case Event::kEventCountEvent:
        return "EVENT_COUNT";
      case Event::kElapsedTimeEvent:
        return "ELAPSED_TIME";
      case Event::kFrameRateEvent:
        return "FRAME_RATE";
      case Event::kMemoryUsageEvent:
        return "MEMORY_USAGE";
      case Event::kIntHistogramEvent:
        return "INT_HISTOGRAM";
      case Event::kOccurrenceEvent:
        return "OCCURRENCE";
      case Event::kIntegerEvent:
        return "INTEGER";
      case Event::kIntegerHistogramEvent:
        return "INTEGER_HISTOGRAM";
      case Event::kStringEvent:
        return "STRING";
      case Event::kCustomEvent:
        return "CUSTOM";
      default:
        return "UNKNOWN_CASE";
    }
  }
  void write_value(std::ostream& stream) { stream << v(); }

 private:
  const Event::TypeCase& v_;
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_H_
