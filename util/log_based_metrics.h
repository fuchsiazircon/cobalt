// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// This file includes macros to make it easier to log in a standardized format
// so that we can create logs-based metrics for stackdriver.
//
// https://cloud.google.com/logging/docs/logs-based-metrics/


#ifndef COBALT_UTIL_LOG_BASED_METRICS_H_
#define COBALT_UTIL_LOG_BASED_METRICS_H_

#define LOG_STACKDRIVER_METRIC(level, metric_id) LOG(level) << \
  "Logs-Based Stackdriver Metric [" << (metric_id) << "] "

#define LOG_BOOL_STACKDRIVER_METRIC(level, metric_id, value) \
  LOG_STACKDRIVER_METRIC(level, metric_id) << "BoolValue [" << (value) << "] "

#define LOG_INT_STACKDRIVER_METRIC(level, metric_id, value) \
  LOG_STACKDRIVER_METRIC(level, metric_id) << "IntValue [" << (value) << "] "

#define LOG_STRING_STACKDRIVER_METRIC(level, metric_id, value) \
  LOG_STACKDRIVER_METRIC(level, metric_id) << "StrValue [" << (value) << "] "

#endif  // COBALT_UTIL_LOG_BASED_METRICS_H_
