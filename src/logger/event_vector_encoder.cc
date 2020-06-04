// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/event_vector_encoder.h"

namespace cobalt::logger {

uint32_t GetNumEventCodes(const MetricDefinition::MetricDimension &metric_dim) {
  // If the dimension has a max_event_code, return that + 1
  if (metric_dim.max_event_code() != 0u) {
    return metric_dim.max_event_code() + 1;
  }
  // Otherwise, return the number of keys in event_codes().
  return metric_dim.event_codes_size();
}

}
