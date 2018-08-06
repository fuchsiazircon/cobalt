// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_PROJECT_PROFILE_H_
#define COBALT_LOGGER_PROJECT_PROFILE_H_

#include "config/metric_definition.pb.h"

namespace cobalt {
namespace logger {

class ProjectProfile {
 public:
  ProjectProfile(uint32_t customer_id, uint32_t project_id,
                 std::string customer_name, std::string project_name,
                 std::unique_ptr<MetricDefinitions> metric_definitions);

  const MetricDefinition* GetMetric(const std::string& metric_name) const;
  const std::string DebugString() const;

  uint32_t customer_id() const { return customer_id_; }
  uint32_t project_id() const { return project_id_; }

 private:
  const uint32_t customer_id_;
  const uint32_t project_id_;
  const std::string customer_name_;
  const std::string project_name_;
  const std::unique_ptr<MetricDefinitions> metric_definitions_;
  std::map<const std::string, const MetricDefinition*> metrics_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_PROFILE_H_
