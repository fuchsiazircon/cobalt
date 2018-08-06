// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/project_profile.h"

namespace cobalt {
namespace logger {

const MetricDefinition* ProjectProfile::Metric(
    const std::string& metric_name) const {
  return nullptr;
}

}  // namespace logger
}  // namespace cobalt
