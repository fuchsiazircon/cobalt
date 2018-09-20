// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_METRICS_METRIC_H_
#define COBALT_METRICS_METRIC_H_

#include <string>

namespace cobalt {
namespace metrics {

class Metric {
 public:
  explicit Metric(const std::string &name, int64_t value = 0);
  virtual ~Metric() {}

  std::string GetName() const;
  virtual void Add(int64_t value);
  virtual void Set(int64_t value);

  virtual void Report() {}

 private:
  std::string name_;
  int64_t value_;
};

}  // namespace metrics
}  // namespace cobalt

#endif  // COBALT_METRICS_METRIC_H_
