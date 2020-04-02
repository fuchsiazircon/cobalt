// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/histogram.h"

#include "src/lib/statusor/statusor.h"
#include "src/lib/util/status.h"
#include "src/lib/util/status_codes.h"
#include "src/registry/metric_definition.pb.h"

using cobalt::lib::statusor::StatusOr;
using cobalt::util::Status;

namespace cobalt {
namespace {
uint32_t DimensionsCardinality(const MetricDefinition& metric_def) {
  uint32_t cardinality = 1;
  for (auto it = metric_def.metric_dimensions().begin(); it != metric_def.metric_dimensions().end();
       ++it) {
    cardinality *= (it->max_event_code() + 1);
  }

  return cardinality;
}
}  // namespace

StatusOr<uint32_t> EventVectorToHistogramIndex(const std::vector<uint32_t>& event_vector,
                                               const MetricDefinition& metric_def) {
  if (event_vector.size() != static_cast<size_t>(metric_def.metric_dimensions_size())) {
    return Status(util::INVALID_ARGUMENT,
                  "The event_vector size does not match the metric_dimensions size.");
  }
  uint32_t mul = 1;
  uint32_t index = 0;
  for (uint32_t i = 0; i < event_vector.size(); i++) {
    index += (event_vector[i] * mul);
    mul *= (metric_def.metric_dimensions(i).max_event_code() + 1);
  }
  return index;
}

StatusOr<std::vector<uint32_t>> HistogramIndexToEventVector(uint32_t index,
                                                            const MetricDefinition& metric_def) {
  if (index > MaxHistogramIndex(metric_def)) {
    return Status(util::INVALID_ARGUMENT, "index is larger than maximum index.");
  }
  std::vector<uint32_t> event_vector(metric_def.metric_dimensions_size(), 0);
  uint32_t divisor = DimensionsCardinality(metric_def);

  for (int i = metric_def.metric_dimensions_size() - 1; i >= 0; --i) {
    divisor = divisor / (metric_def.metric_dimensions(i).max_event_code() + 1);
    event_vector[i] = index / divisor;
    index = index % divisor;
  }

  return event_vector;
}

uint32_t MaxHistogramIndex(const MetricDefinition& metric_def) {
  return DimensionsCardinality(metric_def) - 1;
}

}  // namespace cobalt
