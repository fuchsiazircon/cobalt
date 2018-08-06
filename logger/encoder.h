// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_ENCODER_H_
#define COBALT_LOGGER_ENCODER_H_

#include <memory>
#include <string>

#include "./observation.pb.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"
#include "encoder/client_secret.h"
#include "encoder/system_data.h"
#include "logger/project_context.h"
#include "logger/status.h"
#include "util/crypto_util/random.h"

namespace cobalt {
namespace logger {

class Encoder {
 public:
  Encoder(encoder::ClientSecret client_secret,
          const encoder::SystemDataInterface* system_data);

  // The output of the Encode*() methods is a triple consisting of a status
  // and, if the status is kOK, a new observation and its metadata. The
  // observation will have been assigned a new quasi-unique |random_id|.
  struct Result {
    Status status;
    std::unique_ptr<Observation2> observation;
    std::unique_ptr<ObservationMetadata> metadata;
  };

  Result EncodeBasicRapporObservation(const Project& project,
                                      const MetricDefinition& metric,
                                      const ReportDefinition& report,
                                      uint32_t day_index,
                                      uint32_t event_type_index) const;

  Result EncodeIntegerEventObservation(const Project& project,
                                       const MetricDefinition& metric,
                                       const ReportDefinition& report,
                                       uint32_t day_index,
                                       uint32_t event_type_index,
                                       const std::string component,
                                       int64_t value) const;

  typedef std::unique_ptr<google::protobuf::RepeatedPtrField<HistogramBucket>>
      HistogramPtr;

  // Note: Does not validate |histogram| against |metric|. That is the
  // caller's responsibility.
  Result EncodeHistogramObservation(const Project& project,
                                    const MetricDefinition& metric,
                                    const ReportDefinition& report,
                                    uint32_t day_index,
                                    uint32_t event_type_index,
                                    const std::string component,
                                    HistogramPtr histogram) const;

  Result EncodeRapporObservation(const Project& project,
                                 const MetricDefinition& metric,
                                 const ReportDefinition& report,
                                 uint32_t day_index, std::string str) const;

  Result EncodeForculusObservation(const Project& project,
                                   const MetricDefinition& metric,
                                   const ReportDefinition& report,
                                   uint32_t day_index, std::string str) const;

 private:
  Result InitializeObservation(const MetricDefinition& metric,
                               const ReportDefinition& report,
                               uint32_t day_index) const;

  const encoder::ClientSecret client_secret_;
  const encoder::SystemDataInterface* system_data_;
  mutable crypto::Random random_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_ENCODER_H_
