// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/project_profile.h"

#include <sstream>

#include "./logging.h"

namespace cobalt {
namespace logger {

ProjectProfile::ProjectProfile(
    uint32_t customer_id, uint32_t project_id, std::string customer_name,
    std::string project_name,
    std::unique_ptr<MetricDefinitions> metric_definitions)
    : customer_id_(customer_id),
      project_id_(project_id),
      customer_name_(std::move(customer_name)),
      project_name_(std::move(project_name)),
      metric_definitions_(std::move(metric_definitions)) {
  for (const auto& metric : metric_definitions_->metric()) {
    if (metric.customer_id() == customer_id_ &&
        metric.project_id() == project_id_) {
      metrics_[metric.metric_name()] = &metric;
    } else {
      LOG(ERROR) << "ProjectProfile constructor found a MetricDefinition "
                    "for the wrong project. Expected customer "
                 << customer_name_ << " (id=" << customer_id_ << "), project "
                 << project_name << " (id=" << project_id_
                 << "). Found customer_id=" << metric.customer_id()
                 << " project_id=" << metric.project_id();
    }
  }
}

const MetricDefinition* ProjectProfile::GetMetric(
    const std::string& metric_name) const {
  auto iter = metrics_.find(metric_name);
  if (iter == metrics_.end()) {
    return nullptr;
  }
  return iter->second;
}

const std::string ProjectProfile::DebugString() const {
  std::ostringstream stream;
  stream << customer_name_ << "." << project_name_;
  return stream.str();
}

}  // namespace logger
}  // namespace cobalt
