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

ConcreteInternalMetrics::ConcreteInternalMetrics(
    std::unique_ptr<LoggerInterface> logger)
    : logger_(std::move(logger)) {
  CHECK(logger_);
}

void ConcreteInternalMetrics::LoggerCalled(
    LoggerCallsMadeEventType event_type) {
  logger_->LogEvent(kLoggerCallsMadeMetricId,
                    static_cast<uint32_t>(event_type));
}

}  // namespace logger
}  // namespace cobalt
