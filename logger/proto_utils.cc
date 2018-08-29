// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>

#include "logger/proto_utils.h"

namespace cobalt {
namespace logger {

std::string ProtoUtils::EnumName(MetricDefinition::MetricType metric_type) {
  return MetricDefinition_MetricType_Name(metric_type);
}

}  // namespace logger
}  // namespace cobalt
