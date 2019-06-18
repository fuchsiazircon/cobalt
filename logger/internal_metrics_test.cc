// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/internal_metrics.h"

#include <vector>

#include "./gtest.h"
#include "logger/logger_test_utils.h"

namespace cobalt {
namespace logger {

TEST(InternalMetricsImpl, PauseWorksLoggerCalled) {
  Project project;
  testing::FakeLogger logger;
  InternalMetricsImpl metrics(&logger);
  ASSERT_EQ(logger.call_count(), 0);
  metrics.LoggerCalled(
      LoggerCallsMadeMetricDimensionLoggerMethod::LogMemoryUsage, project);
  ASSERT_EQ(logger.call_count(), 2);
  metrics.PauseLogging();
  for (int i = 0; i < 100; i++) {
    metrics.LoggerCalled(
        LoggerCallsMadeMetricDimensionLoggerMethod::LogMemoryUsage, project);
  }
  metrics.ResumeLogging();
  ASSERT_EQ(logger.call_count(), 2);
}

TEST(InternalMetricsImpl, PauseWorksBytesUploaded) {
  uint32_t customer_id = 1;
  uint32_t project_id = 2;

  testing::FakeLogger logger;
  InternalMetricsImpl metrics(&logger);

  ASSERT_EQ(logger.call_count(), 0);
  metrics.BytesUploaded(PerDeviceBytesUploadedMetricDimensionStatus::Attempted,
                        123, customer_id, project_id);
  ASSERT_EQ(logger.call_count(), 1);

  metrics.PauseLogging();
  for (int i = 0; i < 100; i++) {
    metrics.BytesUploaded(
        PerDeviceBytesUploadedMetricDimensionStatus::Attempted, 123,
        customer_id, project_id);
  }
  metrics.ResumeLogging();
  ASSERT_EQ(logger.call_count(), 1);
}

TEST(InternalMetricsImpl, PauseWorksBytesStored) {
  uint32_t customer_id = 1;
  uint32_t project_id = 2;

  testing::FakeLogger logger;
  InternalMetricsImpl metrics(&logger);

  ASSERT_EQ(logger.call_count(), 0);
  metrics.BytesStored(PerProjectBytesStoredMetricDimensionStatus::Attempted,
                      123, customer_id, project_id);
  ASSERT_EQ(logger.call_count(), 1);

  metrics.PauseLogging();
  for (int i = 0; i < 100; i++) {
    metrics.BytesStored(PerProjectBytesStoredMetricDimensionStatus::Attempted,
                        123, customer_id, project_id);
  }
  metrics.ResumeLogging();
  ASSERT_EQ(logger.call_count(), 1);
}

}  // namespace logger
}  // namespace cobalt
