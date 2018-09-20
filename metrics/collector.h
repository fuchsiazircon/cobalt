// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_METRICS_COLLECTOR_H_
#define COBALT_METRICS_COLLECTOR_H_

#include <map>
#include <memory>
#include <string>

#include "metrics/metric.h"
#include "util/status.h"

namespace cobalt {
namespace metrics {

class Collector {
 public:
  util::Status RegisterMetric(std::unique_ptr<Metric> metric);

  util::Status AddToMetric(const std::string &metric_name, int64_t value);
  util::Status SetMetric(const std::string &metric_name, int64_t value);

  void Report();

 private:
  util::Status FindMetric(const std::string &metric_name) const;

  std::map<std::string, std::unique_ptr<Metric>> metrics_;
};

}  // namespace metrics
}  // namespace cobalt

#endif  // COBALT_METRICS_COLLECTOR_H_
