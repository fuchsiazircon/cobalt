// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/internal_logger.h"

#include <memory>
#include <string>
#include <utility>

namespace cobalt {
namespace logger {

InternalLogger::InternalLogger(std::unique_ptr<LoggerInterface> logger)
    : logger_(std::move(logger)) {}

#define TRY_CALL(MethodName, args...) \
  if (logger_) {                      \
    return logger_->MethodName(args); \
  }                                   \
  return Status::kOK;

Status InternalLogger::LogEvent(uint32_t metric_id, uint32_t event_type_index) {
  TRY_CALL(LogEvent, metric_id, event_type_index);
}

Status InternalLogger::LogEventCount(uint32_t metric_id,
                                     uint32_t event_type_index,
                                     const std::string& component,
                                     int64_t period_duration_micros,
                                     uint32_t count) {
  TRY_CALL(LogEventCount, metric_id, event_type_index, component,
           period_duration_micros, count);
}

Status InternalLogger::LogElapsedTime(uint32_t metric_id,
                                      uint32_t event_type_index,
                                      const std::string& component,
                                      int64_t elapsed_micros) {
  TRY_CALL(LogElapsedTime, metric_id, event_type_index, component,
           elapsed_micros);
}

Status InternalLogger::LogFrameRate(uint32_t metric_id,
                                    uint32_t event_type_index,
                                    const std::string& component, float fps) {
  TRY_CALL(LogFrameRate, metric_id, event_type_index, component, fps);
}

Status InternalLogger::LogMemoryUsage(uint32_t metric_id,
                                      uint32_t event_type_index,
                                      const std::string& component,
                                      int64_t bytes) {
  TRY_CALL(LogMemoryUsage, metric_id, event_type_index, component, bytes);
}

Status InternalLogger::LogIntHistogram(uint32_t metric_id,
                                       uint32_t event_type_index,
                                       const std::string& component,
                                       HistogramPtr histogram) {
  TRY_CALL(LogIntHistogram, metric_id, event_type_index, component,
           std::move(histogram));
}

Status InternalLogger::LogString(uint32_t metric_id, const std::string& str) {
  TRY_CALL(LogString, metric_id, str);
}

Status InternalLogger::LogCustomEvent(uint32_t metric_id,
                                      EventValuesPtr event_values) {
  TRY_CALL(LogCustomEvent, metric_id, std::move(event_values));
}

}  // namespace logger
}  // namespace cobalt
