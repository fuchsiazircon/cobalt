// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/event_aggregator.h"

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

Status EventAggregator::UpdateAggregationConfigs(
    std::map<std::string, AggregationConfig> configs) {
  for (auto pair = configs.begin(); pair != configs.end(); pair++) {
    if (local_aggregate_store_->aggregates().count(pair->first) == 0) {
      LocalAggregateStoreValue store_value;
      *(store_value.mutable_aggregation_config()) = std::move(pair->second);
      (*local_aggregate_store_->mutable_aggregates())[std::move(pair->first)] =
          store_value;
    }
  }
  return kOK;
}

Status EventAggregator::UpdateUniqueActivesAggregation(
    const std::string& store_key, Event* event) const {
  if (local_aggregate_store_->aggregates().count(store_key) == 0) {
    LOG(ERROR) << "The Local Aggregate Store received an unexpected key.";
    return kInvalidArguments;
  }

  if (!event->has_occurrence_event()) {
    LOG(ERROR) << "EventAggregator::UpdateUniqueActivesAggregation can only "
                  "handle OccurrenceEvents.";
    return kInvalidArguments;
  }
  uint32_t event_type_index = event->occurrence_event().event_type_index();
  uint32_t day_index = event->day_index();
  auto aggregates_by_event_type = (local_aggregate_store_->mutable_aggregates()
                                       ->at(store_key)
                                       .mutable_by_event_type());
  if (aggregates_by_event_type->count(event_type_index) == 0) {
    DailyAggregates daily_aggregates;
    (*aggregates_by_event_type)[event_type_index] = daily_aggregates;
  }
  auto aggregates_by_day_index =
      aggregates_by_event_type->at(event_type_index).mutable_by_day_index();
  if (aggregates_by_day_index->count(day_index) == 0) {
    DailyAggregate daily_aggregate;
    (*aggregates_by_day_index)[day_index] = daily_aggregate;
  }
  aggregates_by_day_index->at(day_index)
      .mutable_activity_daily_aggregate()
      ->set_activity_indicator(true);
  return kOK;
}

Status EventAggregator::GenerateObservations(uint32_t final_day_index,
                                             size_t infill_days) {
  for (auto pair : local_aggregate_store_->aggregates()) {
    AggregationConfig config = pair.second.aggregation_config();

    Project project;
    project.ParseFromString(config.project());

    MetricDefinition metric;
    metric.ParseFromString(config.metric());

    ReportDefinition report;
    report.ParseFromString(config.report());

    auto metric_ref = MetricRef(&project, &metric);
    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED:
        switch (report.report_type()) {
          case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
            auto status = GenerateUniqueActivesObservations(
                pair.second.mutable_by_event_type(), &report, metric_ref,
                final_day_index, metric.max_event_type_index(), infill_days);
            if (status != kOK) {
              return status;
            }
          }
          default:
            continue;
        }
      default:
        continue;
    }
  }
  return kOK;
}

Status EventAggregator::GarbageCollect(uint32_t day_index) {
  for (auto pair : local_aggregate_store_->aggregates()) {
    // Determine the largest window size in the report associated to this
    // key-value pair.
    uint32_t max_window_size = 1;
    for (auto window_size : pair.second.aggregation_config().window_size()) {
      if (window_size > max_window_size) {
        max_window_size = window_size;
      }
    }
    // For each event type index, iterate over the sub-map of local aggregates
    // keyed by day index. Keep buckets with day indices greater than
    // |day_index| - |max_window_size|, and remove all buckets with smaller day
    // indices.
    for (auto event_type_aggregates : pair.second.by_event_type()) {
      for (auto day_aggregates : event_type_aggregates.second.by_day_index()) {
        if (day_aggregates.first <= day_index - max_window_size) {
          local_aggregate_store_->mutable_aggregates()
              ->at(pair.first)
              .mutable_by_event_type()
              ->at(event_type_aggregates.first)
              .mutable_by_day_index()
              ->erase(day_aggregates.first);
        }
      }
      // If the day index map under this event type index is empty, remove the
      // event type index from the event type index map under this
      // LocalAggregationKey.
      if (local_aggregate_store_->aggregates()
              .at(pair.first)
              .by_event_type()
              .at(event_type_aggregates.first)
              .by_day_index()
              .empty()) {
        local_aggregate_store_->mutable_aggregates()
            ->at(pair.first)
            .mutable_by_event_type()
            ->erase(event_type_aggregates.first);
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateUniqueActivesObservations(
    ::google::protobuf::Map<::google::protobuf::uint32, DailyAggregates>*
        aggregates_by_event_type,
    const ReportDefinition* report, const MetricRef metric_ref,
    const uint32_t final_day_index, const uint32_t max_event_type_index,
    const size_t infill_days) const {
  Status status;
  if (infill_days > final_day_index) {
    LOG(ERROR) << "Received request to fill in too many days.";
  }
  auto obs_day_index =
      (final_day_index - infill_days > aggregates_by_day_index->last_sent() + 1)
          ? (final_day_index - infill_days)
          : (aggregates_by_event_type->last_sent() + 1);
  while (obs_day_index <= final_day_index) {
    for (uint32_t event_type_index = 0; event_type_index < max_event_type_index;
         event_type_index++) {
      // If no occurrences have been logged for this event type index, generate
      // a negative Observation for each window size specified in |report|.
      if (aggregates_by_event_type->count(event_type_index) == 0) {
        for (auto window_size : report->window_size()) {
          status = GenerateSingleUniqueActivesObservation(
              metric_ref, report, obs_day_index, event_type_index,
              max_event_type_index, false, window_size);
          if (status != kOK) {
            return status;
          }
        }
      } else {
        // If an occurrence been logged for this event type index, then
        // for each window size, check whether a logged occurrence fell within
        // the window and generate a positive or null Observation
        // accordingly.
        auto daily_aggregates =
            (*aggregates_by_day_index)[event_type_index].by_day_index();
        for (auto window_size : report->window_size()) {
          bool was_active = false;
          for (auto day_index = obs_day_index;
               day_index > obs_day_index - window_size; day_index--) {
            if (daily_aggregates.count(day_index) > 0 &&
                daily_aggregates.at(day_index)
                        .activity_daily_aggregate()
                        .activity_indicator() == true) {
              was_active = true;
              break;
            }
          }
          status = GenerateSingleUniqueActivesObservation(
              metric_ref, report, obs_day_index, event_type_index,
              max_event_type_index, was_active, window_size);
          if (status != kOK) {
            return status;
          }
        }
        (*aggregates_by_day_index)[event_
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateSingleUniqueActivesObservation(
    const MetricRef metric_ref, const ReportDefinition* report,
    const uint32_t final_day_index, const uint32_t event_type_index,
    const uint32_t max_event_type_index, bool was_active,
    uint32_t window_size) const {
  auto encoder_result = encoder_->EncodeUniqueActivesObservation(
      metric_ref, report, final_day_index, event_type_index,
      max_event_type_index, was_active, window_size);
  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  if (encoder_result.observation == nullptr ||
      encoder_result.metadata == nullptr) {
    LOG(ERROR) << "Failed to encode UniqueActivesObservation";
    return kOther;
  }

  auto writer_status = observation_writer_->WriteObservation(
      *encoder_result.observation, std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

}  // namespace logger
}  // namespace cobalt
