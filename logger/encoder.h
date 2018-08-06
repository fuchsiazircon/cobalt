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

// An Encoder is used for creating Observations, including applying any
// privacy-preserving encodings that may be employed. An Observation
// is the unit of encoded data that is sent from a client device to the Shuffler
// and ultimately to the Analyzer.
//
// Observations are derived from Events. Events are the raw data directly
// logged by a Cobalt user on the client system.
//
// There are two broad categories of Observations: immediate Observations and
// locally-aggregated observations. An immediate Observation is generated
// directly from a single Event at the time the Event is logged. A
// locally-aggregated Observation is computed based on the data of many
// logged Events over a period of time.
//
// An Observation is associated with a Metric and this means that the
// Observation is derived from one or more Events belonging to that Metric.
//
// An Observation is always generated for a particular Report. The Report
// definition indicates whether the Observation should be an immediate or
// locally aggregated Observation and how the Observation should be encoded.
//
// An Observation is always tagged with a day_index indicating the day on
// which the Observation was encoded. For immediate Observations this will
// be the same as the day the corresponding Event was logged. For
// locally-aggregated Observations this will be the day the aggregation was
// completed.
//
// An Observation is always associated with an instance of ObservationMetadata
// that contains the metric_id, report_id and day_index, among other data.
//
// There will usually be a singleton instance of Encoder on a client device.
// The Encoder interface is not exposed directly to Cobalt users. Instead it
// is used by the Logger implementation in order to encode immediate
// Observations and it is used by the (TODO(pesk@) insert component name here)
// to encode locally-aggregated Observations.
//
// Historical note: This Encoder class is in the |logger| package and was
// created as part of Cobalt 1.0. There is also an older class named "Encoder"
// in the |encoder| package that was created as part of Cobalt 0.1. In Cobalt
// 0.1 there were only immediate Observations, there was no Logger class, and
// the older Encoder class played the role of both the newer Logger and the
// newer Encoder. During the transition from Cobalt 0.1 to Cobalt 1.0
// code in the logger package may reference code in the older encoder package.
class Encoder {
 public:
  // Constructor
  //
  // client_secret: A random secret that is generated once on the client
  //     and then persisted by the client and used repeatedly. It is used  as
  //     an input by some of the encodings.
  //
  // system_data: Used to obtain the SystemProfile, a filtered copy of which
  //     will be included in the generated ObservationMetadata. The Encoder does
  //     not take ownership of system_data and system_data is allowed to be
  //     NULL, in which case no SystemProfile will be added to the
  //     ObservationMetadata.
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

  // Encodes an Observation of type BasicRapporObservation.
  //
  // Known use cases:
  // (i) Construct an immediate Observation based on the |event_type_index| from
  // an OccurenceEvent.
  //
  // |report| Must have |local_privacy_noise_level| set.
  //
  // |value_index| The index  to encode using Basic RAPPOR. The
  // Basic RAPPOR configuration is specified in the ReportDefinition.
  Result EncodeBasicRapporObservation(const ProjectId& project,
                                      const MetricDefinition& metric,
                                      const ReportDefinition& report,
                                      uint32_t day_index,
                                      uint32_t value_index) const;

  // Encodes an Observation of type IntegerEventObservation.
  //
  //
  // immediate Observation of type IntegerEventObservation based
  // on the data from a CountEvent.
  //
  // |event_type_index|, |component|, |value| are from the  CountEvent.
  Result EncodeIntegerEventObservation(const ProjectId& project,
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
  Result EncodeHistogramObservation(const ProjectId& project,
                                    const MetricDefinition& metric,
                                    const ReportDefinition& report,
                                    uint32_t day_index,
                                    uint32_t event_type_index,
                                    const std::string component,
                                    HistogramPtr histogram) const;

  Result EncodeRapporObservation(const ProjectId& project,
                                 const MetricDefinition& metric,
                                 const ReportDefinition& report,
                                 uint32_t day_index, std::string str) const;

  Result EncodeForculusObservation(const ProjectId& project,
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
