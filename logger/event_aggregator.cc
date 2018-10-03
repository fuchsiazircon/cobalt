// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/event_aggregator.h"

#include <google/protobuf/message.h>
#include <string>

#include "algorithms/rappor/rappor_config_helper.h"
#include "logger/project_context.h"
#include "util/crypto_util/base64.h"

namespace cobalt {

using crypto::Base64Decode;
using crypto::Base64Encode;
using ::google::protobuf::MessageLite;
using rappor::RapporConfigHelper;

namespace logger {

namespace {

// Given a proto message, populates a string with the base64 encoding of the
// serialized message.
void SerializeToBase64(const MessageLite& message,
                       std::string* encoded_message) {
  std::string serialized_message;
  message.SerializeToString(&serialized_message);
  Base64Encode(serialized_message, encoded_message);
}

// Given the base64 encoding of a serialized proto message, recovers the
// message.
void DeserializeFromBase64(std::string encoded_message, MessageLite* message) {
  std::string serialized_message;
  Base64Decode(encoded_message, &serialized_message);
  message->ParseFromString(serialized_message);
}

}  // namespace

EventAggregator::EventAggregator(const Encoder* encoder,
                                 const ObservationWriter* observation_writer,
                                 LocalAggregateStore* local_aggregate_store)
    : encoder_(encoder),
      observation_writer_(observation_writer),
      local_aggregate_store_(local_aggregate_store) {}

Status EventAggregator::UpdateAggregationConfigs(
    const ProjectContext& project_context) {
  std::string stored_project;
  std::string stored_metric;
  std::string stored_report;
  std::string key;

  SerializeToBase64(project_context.project(), &stored_project);

  LocalAggregationKey key_data;
  key_data.set_customer_id(project_context.project().customer_id());
  key_data.set_project_id(project_context.project().project_id());

  // A helper map to store serializations of MetricDefinitions which have a
  // locally aggregated report. Keyed by metric ID.
  std::map<uint32_t, std::string> metrics;
  for (const auto& metric : project_context.metric_definitions()->metric()) {
    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED: {
        key_data.set_metric_id(metric.id());
        for (const auto& report : metric.reports()) {
          switch (report.report_type()) {
            case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
              key_data.set_report_id(report.id());
              SerializeToBase64(key_data, &key);
              if (local_aggregate_store_->aggregates().count(key) == 0) {
                if (metrics.find(metric.id()) == metrics.end()) {
                  SerializeToBase64(metric, &stored_metric);
                  metrics[metric.id()] = stored_metric;
                }
                SerializeToBase64(report, &stored_report);

                AggregationConfig aggregation_config;
                *aggregation_config.mutable_project() = stored_project;
                *aggregation_config.mutable_metric() = metrics[metric.id()];
                *aggregation_config.mutable_report() = stored_report;
                for (auto window_size : report.window_size()) {
                  aggregation_config.add_window_size(window_size);
                }

                LocalAggregateStoreValue value;
                *value.mutable_aggregation_config() = aggregation_config;
                (*local_aggregate_store_->mutable_aggregates())[key] = value;
              }
            }
            default:
              continue;
          }
        }
      }
      default:
        continue;
    }
  }
  return kOK;
}

Status EventAggregator::LogUniqueActivesEvent(const uint32_t report_id,
                                              EventRecord* event_record) const {
  LocalAggregationKey key_data;
  key_data.set_customer_id(event_record->metric->customer_id());
  key_data.set_project_id(event_record->metric->project_id());
  key_data.set_metric_id(event_record->metric->id());
  key_data.set_report_id(report_id);
  std::string key;
  SerializeToBase64(key_data, &key);

  if (local_aggregate_store_->aggregates().count(key) == 0) {
    LOG(ERROR) << "The Local Aggregate Store received an unexpected key.";
    return kInvalidArguments;
  }

  if (!event_record->event->has_occurrence_event()) {
    LOG(ERROR) << "EventAggregator::LogUniqueActivesEvent can only "
                  "handle OccurrenceEvents.";
    return kInvalidArguments;
  }
  uint32_t event_code = event_record->event->occurrence_event().event_code();
  uint32_t day_index = event_record->event->day_index();
  auto aggregates_by_event_code = (local_aggregate_store_->mutable_aggregates()
                                       ->at(key)
                                       .mutable_by_event_code());
  if (aggregates_by_event_code->count(event_code) == 0) {
    DailyAggregates daily_aggregates;
    (*aggregates_by_event_code)[event_code] = daily_aggregates;
  }
  auto aggregates_by_day_index =
      aggregates_by_event_code->at(event_code).mutable_by_day_index();
  if (aggregates_by_day_index->count(day_index) == 0) {
    DailyAggregate daily_aggregate;
    (*aggregates_by_day_index)[day_index] = daily_aggregate;
  }
  aggregates_by_day_index->at(day_index)
      .mutable_activity_daily_aggregate()
      ->set_activity_indicator(true);
  return kOK;
}

Status EventAggregator::GenerateObservations(uint32_t final_day_index) {
  for (auto pair : local_aggregate_store_->aggregates()) {
    AggregationConfig config = pair.second.aggregation_config();

    Project project;
    DeserializeFromBase64(config.project(), &project);
    MetricDefinition metric;
    DeserializeFromBase64(config.metric(), &metric);
    ReportDefinition report;
    DeserializeFromBase64(config.report(), &report);

    auto metric_ref = MetricRef(&project, &metric);
    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED:
        switch (report.report_type()) {
          case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
            auto num_event_codes =
                RapporConfigHelper::BasicRapporNumCategories(metric);
            auto status = GenerateUniqueActivesObservations(
                pair.second.mutable_by_event_code(), &report, metric_ref,
                final_day_index, num_event_codes);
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
    // For each event code, iterate over the sub-map of local aggregates
    // keyed by day index. Keep buckets with day indices greater than
    // |day_index| - |max_window_size|, and remove all buckets with smaller day
    // indices.
    for (auto event_code_aggregates : pair.second.by_event_code()) {
      for (auto day_aggregates : event_code_aggregates.second.by_day_index()) {
        if (day_aggregates.first <= day_index - max_window_size) {
          local_aggregate_store_->mutable_aggregates()
              ->at(pair.first)
              .mutable_by_event_code()
              ->at(event_code_aggregates.first)
              .mutable_by_day_index()
              ->erase(day_aggregates.first);
        }
      }
      // If the day index map under this event code is empty, remove the event
      // code from the event code map under this LocalAggregationKey.
      if (local_aggregate_store_->aggregates()
              .at(pair.first)
              .by_event_code()
              .at(event_code_aggregates.first)
              .by_day_index()
              .empty()) {
        local_aggregate_store_->mutable_aggregates()
            ->at(pair.first)
            .mutable_by_event_code()
            ->erase(event_code_aggregates.first);
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateUniqueActivesObservations(
    ::google::protobuf::Map< ::google::protobuf::uint32, DailyAggregates>*
        aggregates_by_day_index,
    const ReportDefinition* report, const MetricRef metric_ref,
    const uint32_t final_day_index, const uint32_t num_event_codes) const {
  Status status;
  for (uint32_t event_code = 0; event_code < num_event_codes; event_code++) {
    // If no occurrences have been logged for this event code, generate
    // a negative Observation for each window size specified in |report|.
    if (aggregates_by_day_index->count(event_code) == 0) {
      for (auto window_size : report->window_size()) {
        status = GenerateSingleUniqueActivesObservation(
            metric_ref, report, final_day_index, event_code, false,
            window_size);
        if (status != kOK) {
          return status;
        }
      }
    } else {
      // If an occurrence been logged for this event code, then
      // for each window size, check whether a logged occurrence fell within
      // the window and generate a positive or null Observation
      // accordingly.
      auto daily_aggregates =
          (*aggregates_by_day_index)[event_code].by_day_index();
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
        status = GenerateSingleUniqueActivesObservation(
            metric_ref, report, final_day_index, event_code, was_active,
            window_size);
        if (status != kOK) {
          return status;
        }
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateSingleUniqueActivesObservation(
    const MetricRef metric_ref, const ReportDefinition* report,
    const uint32_t final_day_index, const uint32_t event_code, bool was_active,
    uint32_t window_size) const {
  auto encoder_result = encoder_->EncodeUniqueActivesObservation(
      metric_ref, report, final_day_index, event_code, was_active, window_size);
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
