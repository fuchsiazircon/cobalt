// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/event_aggregator.h"

#include <iostream>
#include <string>

#include "logger/project_context.h"

namespace cobalt {
namespace logger {

EventAggregator::EventAggregator(const Encoder* encoder,
                                 const ObservationWriter* observation_writer,
                                 LocalAggregateStore* local_aggregate_store)
    : encoder_(encoder),
      observation_writer_(observation_writer),
      local_aggregate_store_(local_aggregate_store) {}

const std::string EventAggregator::MakeStoreKey(
    const std::string project, const MetricDefinition& metric,
    const ReportDefinition& report) const {
  LocalAggregateStoreKey store_key_proto;
  store_key_proto.set_project(project);
  *(store_key_proto.mutable_metric_definition()) = metric;
  *(store_key_proto.mutable_report_definition()) = report;
  std::string store_key;
  store_key_proto.SerializeToString(&store_key);
  return store_key;
}

Status EventAggregator::UpdateActivityAggregation(
    const std::string project, const ReportDefinition& report,
    EventRecord* event_record) const {
  // Form the key to the local aggregate store.
  // Assume that |event| has type OccurrenceEvent.
  std::string store_key =
      MakeStoreKey(project, *(event_record->metric), report);
  uint32_t event_type_index =
      event_record->event->occurrence_event().event_type_index();
  uint32_t day_index = event_record->event->day_index();
  // If the |store_key| is not already in the store, insert it together with a
  // new LocalAggregateStoreValue.
  if (local_aggregate_store_->local_aggregates().count(store_key) == 0) {
    LocalAggregateStoreValue store_value;
    (*local_aggregate_store_->mutable_local_aggregates())[store_key] =
        store_value;
  }
  // If the LocalAggregateStoreValue at |store_key| does not already contain
  // an entry with index |event_type_index|, insert a new
  // DailyAggregatesByDayIndex map at that event type index.
  auto aggregates_by_event_type =
      (local_aggregate_store_->mutable_local_aggregates()->at(store_key))
          .mutable_aggregates_by_event_type();
  if (aggregates_by_event_type->count(event_type_index) == 0) {
    DailyAggregatesByDayIndex aggregates_by_day_index;
    (*aggregates_by_event_type)[event_type_index] = aggregates_by_day_index;
  }
  // If the store does not already contain a DailyAggregate for the day index of
  // |event| under |store_key| and |event_type_index|, insert a new
  // DailyAggregate at that day index.
  auto daily_aggregates =
      aggregates_by_event_type->at(event_type_index).mutable_daily_aggregates();
  if (daily_aggregates->count(day_index) == 0) {
    DailyAggregate daily_aggregate;
    (*daily_aggregates)[day_index] = daily_aggregate;
  }
  // Set the activity indicator to true for the day index of |event|.
  daily_aggregates->at(day_index)
      .mutable_activity_daily_aggregate()
      ->set_activity_indicator(true);
  return kOK;
}

Status EventAggregator::GenerateSingleActivityObservation(
    const MetricRef metric_ref, const ReportDefinition* report,
    const uint32_t final_day_index, const uint32_t event_type_index,
    const uint32_t max_event_type_index, bool was_active,
    uint32_t window_size) const {
  auto encoder_result = encoder_->EncodeActivityObservation(
      metric_ref, report, final_day_index, event_type_index,
      max_event_type_index, window_size, was_active);
  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  // TODO(pesk): Add a more informative status to logger/status.h for this
  // case?
  if (encoder_result.observation == nullptr ||
      encoder_result.metadata == nullptr) {
    return kOther;
  }
  std::cerr << "Writing activity observation for day index " << final_day_index
            << " and event type index " << event_type_index
            << " and window size " << window_size << " with value "
            << was_active << "\n";
  auto writer_status = observation_writer_->WriteObservation(
      *encoder_result.observation, std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

Status EventAggregator::GenerateActivityObservations(
    ::google::protobuf::Map< ::google::protobuf::uint32,
                             DailyAggregatesByDayIndex>* aggregate_map,
    const ReportDefinition* report, const MetricRef metric_ref,
    const uint32_t final_day_index, const uint32_t max_event_type_index) const {
  Status generator_status;
  // Iterate over all event type indices. Note: iteration is over all indices
  // less than the |max_event_type_index| for this metric, not just over those
  // event type indices which have been assigned a meaning in the
  // MetricDefinition.
  // TODO(pesk): consider generating Observations only for meaningful event type
  // indices.
  for (uint32_t event_type_index = 0; event_type_index < max_event_type_index;
       ++event_type_index) {
    // If no occurrences have been logged for this event type index, generate
    // a negative Observation for each window size specified in |report|.
    if (aggregate_map->count(event_type_index) == 0) {
      for (auto window_size : report->window_size()) {
        generator_status = GenerateSingleActivityObservation(
            metric_ref, report, final_day_index, event_type_index,
            max_event_type_index, false, window_size);
        if (generator_status != kOK) {
          return generator_status;
        }
      }
    } else {
      // If some occurrences have been logged for this event type index, then
      // for each window size, check whether a logged occurrence fell within the
      // window and generate a positive or negative Observation accordingly.
      auto daily_aggregates =
          (*aggregate_map)[event_type_index].daily_aggregates();
      for (auto window_size : report->window_size()) {
        bool was_active = false;
        for (auto day_index = final_day_index;
             day_index > final_day_index - window_size; --day_index) {
          if (daily_aggregates.count(day_index) > 0 &&
              daily_aggregates.at(day_index)
                      .activity_daily_aggregate()
                      .activity_indicator() == true) {
            was_active = true;
            break;
          }
        }
        generator_status = GenerateSingleActivityObservation(
            metric_ref, report, final_day_index, event_type_index,
            max_event_type_index, was_active, window_size);
        if (generator_status != kOK) {
          return generator_status;
        }
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateObservations(uint32_t final_day_index) {
  // Iterate over the keys of the local aggregate store. For each key,
  // parse the Project, MetricDefinition, and ReportDefinition protos.
  for (auto pair : local_aggregate_store_->local_aggregates()) {
    LocalAggregateStoreKey store_key;
    store_key.ParseFromString(pair.first);

    Project project;
    project.ParseFromString(store_key.project());

    auto metric_ref =
        MetricRef(&project, store_key.mutable_metric_definition());

    // Assume for now that all local aggregates in the store are for
    // reports of type UNIQUE_N_DAY_ACTIVES.
    // TODO(pesk): add a switch on store_key.report_definition().report_type()
    // here once we have more locally aggregated report types.
    GenerateActivityObservations(
        pair.second.mutable_aggregates_by_event_type(),
        store_key.mutable_report_definition(), metric_ref, final_day_index,
        store_key.metric_definition().max_event_type_index());
  }
  return kOK;
}

}  // namespace logger
}  // namespace cobalt
