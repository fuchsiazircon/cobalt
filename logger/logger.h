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
#include "third_party/protobuf/src/google/protobuf/repeated_field.h"
#include "util/clock.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace logger {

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

  typedef std::unique_ptr<google::protobuf::RepeatedPtrField<HistogramBucket>>
      HistogramPtr;

  Status LogIntHistogram(const std::string& metric_name,
                         uint32_t event_type_index,
                         const std::string& component, HistogramPtr histogram);

  Status LogString(const std::string& metric_name, const std::string& str);

  // Note(rudominer) LogCustomEvent() is missing because it is still being
  // designed.

 private:
  friend class EventLogger;

  Status WriteObservation(const Observation2& observation,
                          std::unique_ptr<ObservationMetadata> metadata);

  void SetClock(std::unique_ptr<util::ClockInterface> clock) {
    clock_ = std::move(clock);
  }

  const Encoder* encoder_;
  encoder::ObservationStoreWriterInterface* observation_store_;
  encoder::ObservationStoreUpdateRecipient* update_recipient_;
  const util::EncryptedMessageMaker* observation_encrypter_;
  const ProjectContext* project_context_;
  std::unique_ptr<util::ClockInterface> clock_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_LOGGER_H_
