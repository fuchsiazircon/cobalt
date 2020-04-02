// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <vector>

#include "src/lib/statusor/statusor.h"
#include "src/registry/metric_definition.pb.h"

#ifndef COBALT_SRC_LOGGER_HISTOGRAM_H_
#define COBALT_SRC_LOGGER_HISTOGRAM_H_
namespace cobalt {
uint32_t MaxHistogramIndex(const MetricDefinition& metric_def);

cobalt::lib::statusor::StatusOr<uint32_t> EventVectorToHistogramIndex(
    const std::vector<uint32_t>& event_vector, const MetricDefinition& metric_def);

cobalt::lib::statusor::StatusOr<std::vector<uint32_t>> HistogramIndexToEventVector(
    uint32_t index, const MetricDefinition& metric_def);

}  // namespace cobalt

#endif  // COBALT_SRC_LOGGER_HISTOGRAM_H_
