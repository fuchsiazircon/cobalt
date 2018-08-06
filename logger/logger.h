// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_LOGGER_H_
#define COBALT_LOGGER_LOGGER_H_

#include <memory>
#include <string>

#include "./observation.pb.h"
#include "encoder/client_secret.h"
#include "encoder/encoder.h"
#include "encoder/observation_store.h"
#include "encoder/system_data.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"

namespace cobalt {
namespace logger {

enum Status {
  kOK = 0,
  kInvalidArguments = 1,
  kTooBig = 2,
  kFull = 3,
  kOther = 4
};

// One bucket of histogram. This is used by the method LogIntHistogram().
struct HistogramBucket {
  // The index of the bucket. The meaning of the bucket is specified in the
  // Metric definition.
  uint32_t index;

  // The number of values in that bucket.
  uint64_t count;
};

struct CustomEventValue {
  std::string dimension_name;
  ValuePart value;
};

class Logger {
 public:
  Logger(encoder::ClientSecret client_secret,
         event_store::EventStore* event_store,
         encoder::ObservationStore* observation_store,
         const ProjectProfile* project,
         const encoder::SystemDataInterface* system_data);

  Status LogEvent(const std::string& metric_name, uint32_t event_type_index);

  Status LogEventCount(const std::string& metric_name,
                       uint32_t event_type_index, const std::string& component,
                       int64_t period_duration_micros, uint32_t count);

  Status LogIntHistogram(const std::string& metric_name,
                         uint32_t event_type_index,
                         const std::string& component,
                         std::vector<HistogramBucket> histogram);

  Status LogString(const std::string& metric_name, const std::string& s);

  Status LogCustomEvent(const std::string& metric_name,
                        const std::vector<CustomEventValue>& event_values);

 private:
  const encoder::ClientSecret client_secret_;
  event_store::EventStore* event_store_;
  encoder::ObservationStore* observation_store_;
  const ProjectProfile* project_;
  const encoder::SystemDataInterface* system_data_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_LOGGER_H_
