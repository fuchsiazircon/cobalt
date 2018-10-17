// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_INTERNAL_LOGGER_H_
#define COBALT_LOGGER_INTERNAL_LOGGER_H_

#include <memory>
#include <string>

#include "logger/logger_interface.h"

namespace cobalt {
namespace logger {

class InternalLogger : public LoggerInterface {
 public:
  explicit InternalLogger(std::unique_ptr<LoggerInterface> logger);

  Status LogEvent(uint32_t metric_id, uint32_t event_type_index) override;

  Status LogEventCount(uint32_t metric_id, uint32_t event_type_index,
                       const std::string& component,
                       int64_t period_duration_micros, uint32_t count) override;

  Status LogElapsedTime(uint32_t metric_id, uint32_t event_type_index,
                        const std::string& component,
                        int64_t elapsed_micros) override;

  Status LogFrameRate(uint32_t metric_id, uint32_t event_type_index,
                      const std::string& component, float fps) override;

  Status LogMemoryUsage(uint32_t metric_id, uint32_t event_type_index,
                        const std::string& component, int64_t bytes) override;

  Status LogIntHistogram(uint32_t metric_id, uint32_t event_type_index,
                         const std::string& component,
                         HistogramPtr histogram) override;

  Status LogString(uint32_t metric_id, const std::string& str) override;

  Status LogCustomEvent(uint32_t metric_id,
                        EventValuesPtr event_values) override;

 private:
  std::unique_ptr<LoggerInterface> logger_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_INTERNAL_LOGGER_H_
