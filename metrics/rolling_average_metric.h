// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_METRICS_ROLLING_AVERAGE_METRIC_H_
#define COBALT_METRICS_ROLLING_AVERAGE_METRIC_H_

#include <chrono>
#include <map>
#include <string>

#include "metrics/metric.h"

namespace cobalt {
namespace metrics {

class RollingAverageMetric : public Metric {
 public:
  template <class Interval, class RetentionWindow>
  RollingAverageMetric(const std::string &name, Interval interval,
                       RetentionWindow retention_window, int64_t value = 0)
      : Metric(name, value),
        interval_(
            std::chrono::duration_cast<std::chrono::milliseconds>(interval)),
        retention_window_(std::chrono::duration_cast<std::chrono::milliseconds>(
            retention_window_)) {}

  void Add(int64_t value) override;
  void Set(int64_t value) override;

 private:
  std::chrono::milliseconds interval_;
  std::chrono::milliseconds retention_window_;
  std::map<std::chrono::steady_clock::time_point, int64_t> values_;
};

}  // namespace metrics
}  // namespace cobalt

#endif  // COBALT_METRICS_ROLLING_AVERAGE_METRIC_H_
