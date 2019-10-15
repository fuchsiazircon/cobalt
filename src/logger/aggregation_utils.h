// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_
#define COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_

#include "src/registry/aggregation_window.pb.h"

namespace cobalt::logger {

// Creates and returns an OnDeviceAggregationWindow of |num_days| days.
OnDeviceAggregationWindow MakeDayWindow(uint32_t num_days);

// Creates and returns an OnDeviceAggregationWindow of |num_hours| hours.
OnDeviceAggregationWindow MakeHourWindow(uint32_t num_hours);

} // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_
