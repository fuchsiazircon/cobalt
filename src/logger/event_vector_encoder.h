// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/registry/metric_definition.pb.h"

namespace cobalt::logger {

uint64_t EncodeEventVector(std::vector<uint32_t> event_vector, const MetricDefinition &metric_def, const ReportDefinition &report_def);

// Helper function to extract the number of event codes for MetricDimension.
uint32_t GetNumEventCodes(const MetricDefinition::MetricDimension &metric_dim);

}  // namespace cobalt::logger
