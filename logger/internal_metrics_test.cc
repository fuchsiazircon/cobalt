// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/internal_metrics.h"

#include <vector>

#include "./gtest.h"

namespace cobalt {
namespace logger {

class StubLogger : public LoggerInterface {
 public:
  Status LogEvent(uint32_t metric_id, uint32_t event_code) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogEventCount(uint32_t metric_id,
                       const std::vector<uint32_t>& event_codes,
                       const std::string& component,
                       int64_t period_duration_micros,
                       uint32_t count) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogElapsedTime(uint32_t metric_id,
                        const std::vector<uint32_t>& event_codes,
                        const std::string& component,
                        int64_t elapsed_micros) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogFrameRate(uint32_t metric_id,
                      const std::vector<uint32_t>& event_codes,
                      const std::string& component, float fps) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogMemoryUsage(uint32_t metric_id,
                        const std::vector<uint32_t>& event_codes,
                        const std::string& component, int64_t bytes) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogIntHistogram(uint32_t metric_id,
                         const std::vector<uint32_t>& event_codes,
                         const std::string& component,
                         HistogramPtr histogram) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogString(uint32_t metric_id, const std::string& str) override {
    call_count_ += 1;
    return Status::kOK;
  }
  Status LogCustomEvent(uint32_t metric_id,
                        EventValuesPtr event_values) override {
    call_count_ += 1;
    return Status::kOK;
  }

  uint32_t call_count() { return call_count_; }

 private:
  uint32_t call_count_ = 0;
};

TEST(InternalMetricsImpl, PauseWorks) {
  StubLogger logger;
  InternalMetricsImpl metrics(&logger);
  ASSERT_EQ(logger.call_count(), 0);
  metrics.LoggerCalled(
      LoggerCallsMadeMetricDimensionLoggerMethod::LogMemoryUsage);
  ASSERT_EQ(logger.call_count(), 1);
  metrics.PauseLogging();
  for (int i = 0; i < 100; i++) {
    metrics.LoggerCalled(
        LoggerCallsMadeMetricDimensionLoggerMethod::LogMemoryUsage);
  }
  metrics.ResumeLogging();
  ASSERT_EQ(logger.call_count(), 1);
}

}  // namespace logger
}  // namespace cobalt
