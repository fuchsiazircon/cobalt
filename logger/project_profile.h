// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_PROJECT_PROFILE_H_
#define COBALT_LOGGER_PROJECT_PROFILE_H_

#include "config/metric_definition.pb.h"

namespace cobalt {
namespace logger {

class ProjectProfile {
  uint32_t customer_id() const;
  uint32_t project_id() const;

  const MetricDefinition* Metric(const std::string& metric_name) const;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_PROFILE_H_
