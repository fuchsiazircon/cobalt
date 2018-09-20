// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <algorithm>
#include <iostream>

#include "metrics/rolling_average_metric.h"

namespace cobalt {
namespace metrics {

void RollingAverageMetric::Add(int64_t value) {
  auto now = std::chrono::steady_clock::now();
  values_[now] = value;
  int64_t new_value = 0;
  std::chrono::steady_clock::time_point oldest = now;
  std::chrono::steady_clock::time_point newest = now - retention_window_;
  for (auto i = values_.begin(); i != values_.end();) {
    if (i->first < now - retention_window_) {
      i = values_.erase(i);
    } else {
      if (i->first < oldest) {
        oldest = i->first;
      }
      if (i->first > newest) {
        newest = i->first;
      }
      new_value += i->second;

      i++;
    }
  }
  auto intervals =
      std::max(static_cast<int64_t>((newest - oldest) / interval_), 1l);
  Metric::Set(new_value / intervals);
}

void RollingAverageMetric::Set(int64_t value) {
  values_ = {{std::chrono::steady_clock::now(), value}};
  Metric::Set(value);
}

}  // namespace metrics
}  // namespace cobalt
