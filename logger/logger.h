// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_LOGGER_H_
#define COBALT_LOGGER_LOGGER_H_

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "./event.pb.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "encoder/client_secret.h"
#include "encoder/observation_store.h"
#include "encoder/shipping_manager.h"
#include "logger/encoder.h"
#include "logger/project_context.h"
#include "logger/status.h"
#include "util/clock.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace logger {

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
  Logger(const Encoder* encoder,
         encoder::ObservationStoreWriterInterface* observation_store,
         encoder::ObservationStoreUpdateRecipient* update_recipient,
         const util::EncryptedMessageMaker* observation_encrypter,
         const ProjectContext* project);

  Status LogEvent(const std::string& metric_name, uint32_t event_type_index);

  Status LogEventCount(const std::string& metric_name,
                       uint32_t event_type_index, const std::string& component,
                       int64_t period_duration_micros, uint32_t count);

  Status LogElapsedTime(const std::string& metric_name,
                        uint32_t event_type_index, const std::string& component,
                        int64_t elpased_micros);

  Status LogFrameRate(const std::string& metric_name, uint32_t event_type_index,
                      const std::string& component, float fps);

  Status LogMemoryUsage(const std::string& metric_name,
                        uint32_t event_type_index, const std::string& component,
                        int64_t bytes);

  Status LogIntHistogram(const std::string& metric_name,
                         uint32_t event_type_index,
                         const std::string& component,
                         std::vector<HistogramBucket> histogram);

  Status LogString(const std::string& metric_name, const std::string& s);

  Status LogCustomEvent(const std::string& metric_name,
                        const std::vector<CustomEventValue>& event_values);

  void SetClock(std::unique_ptr<util::ClockInterface> clock) {
    clock_ = std::move(clock);
  }

 private:
  struct EventRecord {
    EventRecord();

    const MetricDefinition* metric;
    std::unique_ptr<Event> event;
  };

  Status Log(const std::string metric_name,
             MetricDefinition::MetricType expected_metric_type,
             EventRecord* event_record);

  Status InitializeEvent(const std::string& metric_name,
                         MetricDefinition::MetricType expected_type,
                         EventRecord* event_record);

  Status ValidateEvent(const EventRecord& event_record);

  Status MaybeGenerateImmediateObservation(const ReportDefinition& report,
                                           const EventRecord& event_record);

  Status WriteObservation(const Observation2& observation,
                          std::unique_ptr<ObservationMetadata> metadata);

  Status BadReportType(const MetricDefinition& metric,
                       const ReportDefinition& report);

  const Encoder* encoder_;
  encoder::ObservationStoreWriterInterface* observation_store_;
  encoder::ObservationStoreUpdateRecipient* update_recipient_;
  const util::EncryptedMessageMaker* observation_encrypter_;
  const ProjectContext* project_;
  std::unique_ptr<util::ClockInterface> clock_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_LOGGER_H_
