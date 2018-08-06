// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/project_profile.h"

namespace cobalt {
namespace logger {

const MetricDefinition* ProjectProfile::GetMetric(
    const std::string& metric_name) const {
  return nullptr;
}

uint32_t ProjectProfile::customer_id() const { return 0; }

uint32_t ProjectProfile::project_id() const { return 0; }

const std::string ProjectProfile::DebugString() const { return ""; }

}  // namespace logger
}  // namespace cobalt
