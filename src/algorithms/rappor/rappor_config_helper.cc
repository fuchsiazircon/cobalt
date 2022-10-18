// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/algorithms/rappor/rappor_config_helper.h"

#include <string>

#include "src/logging.h"

namespace cobalt::rappor {

// Sentinel value returned by ProbBitFlip() when the ReportDefinition
// does not contain the necessary settings to determine a value
// for the probability of flipping a bit.
constexpr float RapporConfigHelper::kInvalidProbability = -1.0f;

// We do not support RAPPOR's PRR in Cobalt.
constexpr ProbRR RapporConfigHelper::kProbRR(0.0f);

// Calculates the number of categories based on the metric_definition.
//
// - If there is exactly 1 metric_dimensions, return
//   metric_dimensions[0].max_event_code() + 1 (this is the new registry).
//
// - Otherwise, return 0 and report an error (this is not a supported registry).
size_t RapporConfigHelper::BasicRapporNumCategories(const MetricDefinition& metric_definition) {
  if (metric_definition.metric_dimensions_size() == 1) {
    return metric_definition.metric_dimensions(0).max_event_code() + 1;
  }

  LOG(ERROR) << "Invalid Cobalt registry: Metric " << metric_definition.metric_name() << " has "
             << metric_definition.metric_dimensions_size()
             << " metric_dimensions. (expected exactly 1)";
  return 0;
}

}  // namespace cobalt::rappor
