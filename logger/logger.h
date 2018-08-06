// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_LOGGER_H_
#define COBALT_LOGGER_LOGGER_H_

#include <memory>
#include <string>

#include "./event.pb.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "encoder/client_secret.h"
#include "encoder/observation_store.h"
#include "encoder/shipping_manager.h"
#include "encoder/system_data.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"
#include "util/clock.h"
#include "util/crypto_util/random.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace logger {

enum Status {
  kOK = 0,
  kInvalidArguments = 1,
  kInvalidConfig = 2,
  kTooBig = 3,
  kFull = 4,
  kOther = 5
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
         encoder::ObservationStoreWriterInterface* observation_store,
         encoder::ObservationStoreUpdateRecipient* update_recipient,
         const util::EncryptedMessageMaker* observation_encrypter,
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

  Status GenerateImmediateObservationIfRequired(
      const ReportDefinition& report, const EventRecord& event_record);

  Status GenerateImmediateObservation(const ReportDefinition& report,
                                      const EventRecord& event_record);

  Status InitializeObservation(const MetricDefinition& metric,
                               const ReportDefinition& report,
                               uint32_t day_index, Observation2* observation,
                               ObservationMetadata* metadata);

  Status AddBasicRapporObservation(const MetricDefinition& metric,
                                   const ReportDefinition& report,
                                   uint32_t event_type_index,
                                   Observation2* observation);

  Status AddIntegerEventObservation(const MetricDefinition& metric,
                                   const ReportDefinition& report,
                                   uint32_t event_type_index,
                                   const std::string component,
                                   int64_t value,
                                   Observation2* observation);

  Status WriteObservation(const Observation2& observation,
                          std::unique_ptr<ObservationMetadata> metadata);

  Status BadReportType(const MetricDefinition& metric,
                       const ReportDefinition& report);

  const encoder::ClientSecret client_secret_;
  event_store::EventStore* event_store_;
  encoder::ObservationStoreWriterInterface* observation_store_;
  encoder::ObservationStoreUpdateRecipient* update_recipient_;
  const util::EncryptedMessageMaker* observation_encrypter_;
  const ProjectProfile* project_;
  const encoder::SystemDataInterface* system_data_;
  std::unique_ptr<util::ClockInterface> clock_;
  crypto::Random random_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_LOGGER_H_
