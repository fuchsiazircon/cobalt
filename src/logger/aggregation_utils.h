// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_
#define COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_

#include "src/registry/aggregation_window.pb.h"

namespace cobalt::logger {

OnDeviceAggregationWindow MakeDayWindow(uint32_t num_days) {
  OnDeviceAggregationWindow window;
  window.set_days(AggregationDays(num_days));
  return window;
}

OnDeviceAggregationWindow MakeHourWindow(uint32_t num_hours) {
  OnDeviceAggregationWindow window;
  window.set_hours(AggregationHours(num_hours));
  return window;
}

} // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_AGGREGATION_UTILS_H_
