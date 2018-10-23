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
#include "logger/observation_writer.h"
#include "logger/status.h"

namespace cobalt {
namespace logger {

// The EventAggregator class manages an in-memory store of aggregated values of
// Events logged for locally aggregated report types. For each day, this
// LocalAggregateStore contains an aggregate of the values of logged Events of a
// given type over that day. These daily aggregates are used to produce
// Observations of values aggregated over a rolling window of size specified in
// the ReportDefinition.
//
// Each Logger interacts with the EventAggregator in the following way:
// (1) When the Logger is created, it calls UpdateAggregationConfigs() to
// provide the EventAggregator with the configurations of its locally aggregated
// reports.
// (2) When logging an Event for a locally aggregated report, a Logger calls
// an Update*Aggregation() method with the Event and the LocalAggregationKey of
// the report.
//
// TODO(pesk): Write the following worker thread.
// In the future, a worker thread will do the following on a daily schedule:
// (1) Call GenerateObservations() with the previous day's day index to generate
// all Observations for rolling windows ending on that day index, as well as any
// missing Observations for a specified number of days in the past.
// (2) Call GarbageCollect() to delete daily aggregates which are not needed to
// compute aggregates for any windows of interest in the future.
class EventAggregator {
 public:
  // Constructs an EventAggregator.
  //
  // An EventAggregator maintains daily aggregates of Events in a
  // LocalAggregateStore, uses an Encoder to generate Observations for rolling
  // windows ending on a specified day index, and writes the Observations to an
  // ObservationStore using an ObservationWriter.
  //
  // encoder: the singleton instance of an Encoder on the system.
  //
  // observation_writer: the singleton instance of an ObservationWriter on the
  // system.
  //
  // local_aggregate_store: a LocalAggregateStore proto message.
  //
  // backfill_days: the number of past days for which the EventAggregator
  // generates and sends Observations, in addition to a requested day index. See
  // the comment above EventAggregator::GenerateObservations for more detail.
  EventAggregator(const Encoder* encoder,
                  const ObservationWriter* observation_writer,
                  LocalAggregateStore* local_aggregate_store,
                  const size_t backfill_days = 0);

  // Updates the EventAggregator's view of the set of locally aggregated report
  // configurations.
  //
  // The argument |configs| is a map keyed by serialized LocalAggregationKeys,
  // where the value at a key is the AggregationConfig of the locally aggregated
  // report associated to that LocalAggregationKey. This method invalidates
  // |configs|.
  //
  // This method may be called multiple times during the EventAggregator's
  // lifetime. If a provided LocalAggregationKey is not already a key
  // of the LocalAggregateStore, the new key and its value are added to the
  // LocalAggregateStore. If a provided LocalAggregationKey is already a key of
  // the store, its value is ignored, even if that value differs from the
  // AggregationConfig currently in the LocalAggregateStore under that key.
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
  //
  // In addition, checks whether an Observation has been generated for each
  // rolling window ending on each day up to |backfill_days_| before
  // |day_index|, and generates any missing Observations.
  //
  // Does not generate duplicate Observations when called multiple times with
  // the same day index.
  Status GenerateObservations(uint32_t day_index);

  // Removes from the LocalAggregateStore all daily aggregates which are too old
  // to contribute to their parent report's largest rolling window on the day
  // which is |backfill_days| before |day_index|.
  Status GarbageCollect(uint32_t day_index);

 private:
  friend class LoggerTest;
  friend class EventAggregatorTest;

  // Sets the number of days of Observations to backfill. Increasing this number
  // after data collection has begun will result in corrupted Observations
  // for the number of days equal to the difference between the new value and
  // the old value.
  void set_backfill_days(size_t num_days) { backfill_days_ = num_days; }

  // For a fixed report of type UNIQUE_N_DAY_ACTIVES, generates an Observation
  // for each event type index, for each window size of the report, for the
  // window of that size ending on |final_day_index|. Writes the Observation to
  // an ObservationStore via the ObservationWriter.
  //
  // An Observation is generated even when the store contains no aggregates for
  // a given event type during the rolling window. In this case, the
  // UniqueActivesObservation contains a BasicRapporObservation which is a Basic
  // RAPPOR encoding of a zero bitvector of length |max_event_type_index|.
  Status GenerateUniqueActivesObservations(const std::string& aggregation_key,
                                           const MetricRef metric_ref,
                                           const ReportDefinition* report,
                                           const uint32_t max_event_type_index,
                                           const uint32_t final_day_index);

  // Called by GenerateUniqueActivesObservations to generate a single
  // Observation.
  Status GenerateSingleUniqueActivesObservation(
      const MetricRef metric_ref, const ReportDefinition* report,
      const uint32_t event_type_index, const uint32_t max_event_type_index,
      const uint32_t window_size, const uint32_t final_day_index,
      bool was_active) const;

  const Encoder* encoder_;
  const ObservationWriter* observation_writer_;
  LocalAggregateStore* local_aggregate_store_;
  size_t backfill_days_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_EVENT_AGGREGATOR_H_
