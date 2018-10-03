// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_EVENT_AGGREGATOR_H_
#define COBALT_LOGGER_EVENT_AGGREGATOR_H_

#include <string>

#include "./event.pb.h"
#include "./local_aggregation.pb.h"
#include "./logging.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"
#include "logger/encoder.h"
#include "logger/event_record.h"
#include "logger/observation_writer.h"
#include "logger/status.h"
#include "util/clock.h"

namespace cobalt {
namespace logger {

// The EventAggregator class manages an in-memory store of values formed by
// aggregating Events logged for locally aggregated report types. For each day,
// the LocalAggregateStore contains an aggregate of the values of logged Events
// (if any) over that day, keyed by serialized LocalAggregationKeys, by event
// type index, and by day index. These daily aggregates are used to produce
// Observations of values aggregated over a rolling window of size specified in
// the ReportDefinition.
//
// Each Logger interacts with the EventAggregator in the following way:
// (1) When the Logger is created, it calls UpdateAggregationConfigs() to
// provide the EventAggregator with the configurations of its locally aggregated
// reports.
// (2) When logging an Event for a locally aggregated report, the Logger calls
// an Update*Aggregation() method with the Event and the LocalAggregationKey of
// the report.
//
// TODO(pesk): Write the following worker thread.
// In the future, a worker thread will do the following on a daily schedule:
// (1) Call GenerateObservations() with the previous day's day index to generate
// all Observations for rolling windows ending on that day index.
// (2) Call GarbageCollect() to delete daily aggregates which are not needed to
// compute aggregates for any future windows.
class EventAggregator {
 public:
  // Constructs an EventAggregator.
  //
  // encoder: the singleton instance of an Encoder on the system.
  //
  // observation_writer: the singleton instance of an ObservationWriter on the
  // system.
  //
  // local_aggregate_store: a LocalAggregateStore proto message.
  EventAggregator(const Encoder* encoder,
                  const ObservationWriter* observation_writer,
                  LocalAggregateStore* local_aggregate_store);

  // Updates the EventAggregator's view of the set of locally aggregated report
  // configurations. Each Logger calls this method to provide its
  // ProjectContext's locally aggregate report configurations to the
  // EventAggregator when the Logger is created.
  //
  // The argument |configs| is a map keyed by serialized LocalAggregationKeys,
  // where the value at a key is the AggregationConfig of the locally aggregated
  // report associated to that LocalAggregationKey.
  //
  // Multiple Loggers may provide their configurations to the EventAggregator
  // during its lifetime. If a provided LocalAggregationKey is not already a key
  // of the LocalAggregateStore, this method adds that key and its value to the
  // LocalAggregateStore. If a provided LocalAggregationKey is already a key of
  // the store, its value is ignored, even if that value differs from the
  // AggregationConfig which is in the LocalAggregateStore under that key.
  Status UpdateAggregationConfigs(
      std::map<std::string, AggregationConfig> configs);

  // Updates a daily aggregate associated to a report of type
  // UNIQUE_N_DAY_ACTIVES.
  //
  // store_key: a serialized LocalAggregationKey.
  //
  // event: an Event proto message of type OccurrenceEvent.
  //
  // Returns kOK if the LocalAggregateStore was successfully updated, and
  // kInvalidArguments if either |store_key| was not found in the
  // LocalAggregateStore, or if |event| is not of type OccurrenceEvent.
  //
  // The EventAggregator does not explicitly validate the event type index of
  // |event|, and if the event type index is larger than the associated metric's
  // max_event_type_index then the EventAggregator will form and store an
  // aggregate map for that event type just as it does for a valid event type.
  // However, the EventAggregator will only generate Observations for valid
  // event types, and aggregate maps keyed by invalid event types will be
  // garbage-collected on the same schedule as those keyed by valid event types.
  Status UpdateUniqueActivesAggregation(const std::string& store_key,
                                        Event* event) const;

  // Generates an Observation for each window size in each ReportDefinition
  // known to the EventAggregator (i.e., for each LocalAggregationKey in the
  // LocalAggregateStore), for each event type index less than the parent
  // MetricDefinition's max_event_type_index, for the rolling window ending on
  // |day_index|.
  Status GenerateObservations(uint32_t day_index);

  // Removes from the LocalAggregateStore all daily aggregates which are too old
  // to contribute to their parent report's largest rolling window on
  // |day_index|.
  Status GarbageCollect(uint32_t day_index);

 private:
  friend class LoggerTest;

  // For a fixed report of type UNIQUE_N_DAY_ACTIVES, generates an Observation
  // for each event type index, for each window size of the report, for the
  // window of that size ending on |final_day_index|. Writes the Observation to
  // an ObservationStore via the ObservationWriter.
  //
  // An Observation is generated even when the store contains no aggregates for
  // a given event type during the rolling window. In this case, the
  // UniqueActivesObservation contains a BasicRapporObservation which is a Basic
  // RAPPOR encoding of a zero bitvector of length |max_event_type_index|.
  Status GenerateUniqueActivesObservations(
      ::google::protobuf::Map<::google::protobuf::uint32, DailyAggregates>*
          aggregates_by_day_index,
      const ReportDefinition* report, const MetricRef metric_ref,
      const uint32_t final_day_index,
      const uint32_t max_event_type_index) const;

  // Called by GenerateUniqueActivesObservations to generate a single
  // Observation.
  Status GenerateSingleUniqueActivesObservation(
      const MetricRef metric_ref, const ReportDefinition* report,
      const uint32_t final_day_index, const uint32_t event_type_index,
      const uint32_t max_event_type_index, bool was_active,
      uint32_t window_size) const;

  const Encoder* encoder_;
  const ObservationWriter* observation_writer_;
  LocalAggregateStore* local_aggregate_store_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_EVENT_AGGREGATOR_H_
