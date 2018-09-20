// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "metrics/collector.h"

namespace cobalt {
namespace metrics {

using util::Status;
using util::StatusCode;

Status Collector::RegisterMetric(std::unique_ptr<Metric> metric) {
  if (metrics_.find(metric->GetName()) != metrics_.end()) {
    return Status(StatusCode::ALREADY_EXISTS,
                  "A metric named " + metric->GetName() + " Already exists");
  }
  metrics_[metric->GetName()] = std::move(metric);

  return Status::OK;
}

Status Collector::FindMetric(const std::string &metric_name) const {
  if (metrics_.find(metric_name) == metrics_.end()) {
    return Status(StatusCode::NOT_FOUND,
                  "No metric named " + metric_name + " exists.");
  }
  return Status::OK;
}

Status Collector::AddToMetric(const std::string &metric_name, int64_t value) {
  RETURN_IF_ERROR(FindMetric(metric_name));

  metrics_[metric_name]->Add(value);

  return Status::OK;
}

Status Collector::SetMetric(const std::string &metric_name, int64_t value) {
  RETURN_IF_ERROR(FindMetric(metric_name));

  metrics_[metric_name]->Set(value);

  return Status::OK;
}

void Collector::Report() {
  for (auto i = metrics_.begin(); i != metrics_.end(); i++) {
    i->second->Report();
  }
}

}  // namespace metrics
}  // namespace cobalt
