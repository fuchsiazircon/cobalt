// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/internal_metrics.h"

#include <memory>
#include <string>
#include <utility>

#include "./logging.h"

namespace cobalt {
namespace logger {

namespace {

void LogOnFailure(const std::string& method, const std::string& logger_method,
                  Status status) {
  if (status != kOK) {
    VLOG(1) << "InternalMetricsImpl::" << method << ": " << logger_method
            << "() returned status=" << status;
  }
}

}  // namespace

InternalMetricsImpl::InternalMetricsImpl(LoggerInterface* logger)
    : logger_(logger) {
  CHECK(logger_);
}

void InternalMetricsImpl::LoggerCalled(LoggerCallsMadeEventCode event_code) {
  LogOnFailure("LoggerCalled", "LogEvent",
               logger_->LogEvent(kLoggerCallsMadeMetricId, event_code));
}

void InternalMetricsImpl::BytesSent(int64_t bytes) {
  LogBytes("BytesSent", BytesUsedMetricDimensionType::Send, "wire", bytes);
}

void InternalMetricsImpl::BytesStored(int64_t bytes) {
  LogBytes("BytesStored", BytesUsedMetricDimensionType::Store, "disk", bytes);
}

void InternalMetricsImpl::BytesWritten(int64_t bytes) {
  LogBytes("BytesWritten", BytesUsedMetricDimensionType::Write, "disk", bytes);
}

void InternalMetricsImpl::BytesRead(int64_t bytes) {
  LogBytes("BytesRead", BytesUsedMetricDimensionType::Read, "disk", bytes);
}

void InternalMetricsImpl::LogBytes(const std::string& method,
                                   BytesUsedMetricDimensionType type,
                                   const std::string& component,
                                   int64_t bytes) {
  LogOnFailure(
      method, "LogMemoryUsage",
      logger_->LogMemoryUsage(kBytesUsedMetricId, (std::vector<uint32_t>){type},
                              component, bytes));
}

}  // namespace logger
}  // namespace cobalt
