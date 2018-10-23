// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/event_aggregator.h"

#include <string>

#include "algorithms/rappor/rappor_config_helper.h"
#include "logger/project_context.h"
#include "util/proto_util.h"

namespace cobalt {
// Maximum value of |backfill_days| allowed by the constructor of
// EventAggregator. The constructor of EventAggregator CHECK-fails if a larger
// value is passed.
static const size_t kMaxBackfillDays = 1000;
// Maximum number of days in the aggregation window for a report.
// EventAggregator::GenerateUniqueActivesObservations() CHECK-fails if invoked
// for a report with a larger window size.
static const size_t kMaxWindowSize = 365;

using rappor::RapporConfigHelper;
using util::SerializeToBase64;

namespace logger {

EventAggregator::EventAggregator(const Encoder* encoder,
                                 const ObservationWriter* observation_writer,
                                 LocalAggregateStore* local_aggregate_store,
                                 AggregatedObservationHistory* history,
                                 const size_t backfill_days)
    : encoder_(encoder),
      observation_writer_(observation_writer),
      local_aggregate_store_(local_aggregate_store),
      history_(history) {
  CHECK_LE(backfill_days, kMaxBackfillDays)
      << "backfill_days must be less than or equal to " << kMaxBackfillDays;
}

Status EventAggregator::UpdateAggregationConfigs(
    const ProjectContext& project_context) {
  std::string key;
  ReportAggregationKey key_data;
  key_data.set_customer_id(project_context.project().customer_id());
  key_data.set_project_id(project_context.project().project_id());
  for (const auto& metric : project_context.metric_definitions()->metric()) {
    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED: {
        key_data.set_metric_id(metric.id());
        for (const auto& report : metric.reports()) {
          switch (report.report_type()) {
            case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
              key_data.set_report_id(report.id());
              if (!SerializeToBase64(key_data, &key)) {
                return kInvalidArguments;
              }
              // TODO(pesk): update the EventAggregator's view of a Metric
              // or ReportDefinition when appropriate.
              if (local_aggregate_store_->aggregates().count(key) == 0) {
                AggregationConfig aggregation_config;
                *aggregation_config.mutable_project() =
                    project_context.project();
                *aggregation_config.mutable_metric() =
                    *project_context.GetMetric(metric.id());
                *aggregation_config.mutable_report() = report;
                ReportAggregates report_aggregates;
                *report_aggregates.mutable_aggregation_config() =
                    aggregation_config;
                (*local_aggregate_store_->mutable_aggregates())[key] =
                    report_aggregates;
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

Status EventAggregator::LogUniqueActivesEvent(uint32_t report_id,
                                              EventRecord* event_record) const {
  if (!event_record->event->has_occurrence_event()) {
    LOG(ERROR) << "EventAggregator::LogUniqueActivesEvent can only "
                  "accept OccurrenceEvents.";
    return kInvalidArguments;
  }
  ReportAggregationKey key_data;
  key_data.set_customer_id(event_record->metric->customer_id());
  key_data.set_project_id(event_record->metric->project_id());
  key_data.set_metric_id(event_record->metric->id());
  key_data.set_report_id(report_id);
  std::string key;
  if (!SerializeToBase64(key_data, &key)) {
    return kInvalidArguments;
  }
  auto aggregates = local_aggregate_store_->mutable_aggregates()->find(key);
  if (aggregates == local_aggregate_store_->mutable_aggregates()->end()) {
    LOG(ERROR) << "The Local Aggregate Store received an unexpected key.";
    return kInvalidArguments;
  }
  (*(*aggregates->second.mutable_by_event_code())
        [event_record->event->occurrence_event().event_code()]
            .mutable_by_day_index())[event_record->event->day_index()]
      .mutable_activity_daily_aggregate()
      ->set_activity_indicator(true);
  return kOK;
}

// Iterates over the LocalAggregateStore. For each top-level bucket, calls the
// Generate*Observations() method for the report type corresponding to that
// bucket. Generate*Observations() is called for each day in the backfill period
// as well as for |final_day_index|.
Status EventAggregator::GenerateObservations(uint32_t final_day_index) {
  for (auto pair : local_aggregate_store_->aggregates()) {
    const auto& config = pair.second.aggregation_config();

    const auto& metric = config.metric();
    auto metric_ref = MetricRef(&config.project(), &metric);

    const auto& report = config.report();
    auto max_window_size = 0u;
    for (uint32_t window_size : report.window_size()) {
      if (window_size > max_window_size) {
        max_window_size = window_size;
      }
    }
    // TODO(pesk): Have the config parser verify that each locally aggregated
    // report has at least one window size and that all window sizes are <= the
    // maximum allowed size.
    CHECK_LE(max_window_size, kMaxWindowSize)
        << "All aggregationwindows must contain at most " << kMaxWindowSize
        << " days.";
    if (max_window_size == 0) {
      LOG(ERROR) << "Each locally aggregated report must specify a positive "
                    "window size.";
      return kInvalidConfig;
    }
    if (final_day_index < max_window_size) {
      LOG(ERROR) << "final_day_index must be >= max_window_size.";
      return kInvalidArguments;
    }

    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED: {
        auto num_event_codes =
            RapporConfigHelper::BasicRapporNumCategories(metric);

        switch (report.report_type()) {
          case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
            for (uint32_t obs_day_index = final_day_index - backfill_days_;
                 obs_day_index <= final_day_index; obs_day_index++) {
              auto status = GenerateUniqueActivesObservations(
                  metric_ref, pair.first, pair.second, num_event_codes,
                  max_window_size, obs_day_index);
              if (status != kOK) {
                return status;
              }
            }
          }
          default:
            continue;
        }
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
    for (uint32_t window_size :
         pair.second.aggregation_config().report().window_size()) {
      if (window_size > max_window_size) {
        max_window_size = window_size;
      }
    }
    CHECK_LE(max_window_size, kMaxWindowSize)
        << "All aggregation windows must contain at most " << kMaxWindowSize
        << " days.";
    if (max_window_size == 0) {
      LOG(ERROR) << "Each locally aggregated report must specify a positive "
                    "window size.";
      return kInvalidConfig;
    }
    if (day_index < backfill_days_ + max_window_size) {
      LOG(ERROR) << "day_index must be >= backfill_days_ + max_window_size.";
      return kInvalidArguments;
    }
    // For each event code, iterate over the sub-map of local aggregates
    // keyed by day index. Keep buckets with day indices greater than
    // |day_index| - |backfill_days_| - |max_window_size|, and remove all
    // buckets with smaller day indices.
    for (auto event_code_aggregates : pair.second.by_event_code()) {
      for (auto day_aggregates : event_code_aggregates.second.by_day_index()) {
        if (day_aggregates.first <=
            day_index - backfill_days_ - max_window_size) {
          local_aggregate_store_->mutable_aggregates()
              ->at(pair.first)
              .mutable_by_event_code()
              ->at(event_code_aggregates.first)
              .mutable_by_day_index()
              ->erase(day_aggregates.first);
        }
      }
      // If the day index map under this event code is empty, remove the event
      // code from the event code map under this ReportAggregationKey.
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

// For a report of type UNIQUE_N_DAY_ACTIVES and a day index |final_day_index|,
// generates a UniqueActivesObservation with that day index for each event code
// and window size associated to that report, unless an Observation has already
// been generated for that day index, event code, and window size. This is done
// using the following algorithm.
//
// 1. For each event code and window size of the report:
//
// Query |history_| for the latest date of Observation generation for that event
// code and window size. If that date is later than or equal to
// |final_day_index|, then assume that an Observation has already been generated
// for |final_day_index| for that event code and window size. Otherwise, add the
// event code and window size to a list of the parameters for which we need to
// generate an Observation.
//
// 2. For each event code which is in need of an Observation for at least one
// window size:
//
// Find the latest day index in the period [final_day_index -
// max_window_size + 1, final_day_index], inclusive of endpoints, on which
// that event code occurred. If no occurrence is found, use the default day
// index 0, which falls strictly before the first day of each aggregation
// window for this report.
//
// 3. For each window size corresponding to an event code from step 2:
//
// Check whether the most recent occurrence found in step 2 falls less than
// |window_size| days before |final_day_index|. If so, then the event code
// occurred during the window of |window_size| days ending on |final_day_index|;
// generate an Observation of activity for that event code and window size.
// Otherwise, the event code did not occur in the window; generate an
// Observation of inactivity for that event code and window size. Finally,
// update |history_| with the latest date of Observation generation for that
// report, event code, and window size.
Status EventAggregator::GenerateUniqueActivesObservations(
    const MetricRef metric_ref, const std::string& report_key,
    const ReportAggregates& report_aggregates, uint32_t num_event_codes,
    uint32_t max_window_size, uint32_t final_day_index) const {
  // Keys of |needs_obs| are event codes such that we need to generate an
  // Observation with day index |final_day_index| for at least one window size.
  // The value at a key is a vector of the window sizes for which we need to
  // generate Observations.
  std::map<uint32_t, std::vector<uint32_t>> needs_obs;
  for (uint32_t event_code = 0; event_code < num_event_codes; event_code++) {
    for (uint32_t window_size :
         report_aggregates.aggregation_config().report().window_size()) {
      if (final_day_index >
          LastGeneratedDayIndex(report_key, event_code, window_size)) {
        needs_obs[event_code].push_back(window_size);
      }
    }
  }
  // If |needs_obs| is empty, then all Observations for this report and day
  // index have already been generated; return kOK.
  //
  // Otherwise, generate a UniqueActivesObservation for each window size, for
  // each event code in |needs_obs|.
  for (const auto& pair : needs_obs) {
    auto event_code = pair.first;
    const auto& window_sizes = pair.second;
    uint32_t last_active_day = 0;
    Status status;
    // Find the most recent day in the |max_window_size| days before
    // |final_day_index| on which |event_code| occurred.
    auto daily_aggregates = report_aggregates.by_event_code().find(event_code);
    if (daily_aggregates != report_aggregates.by_event_code().end()) {
      for (uint32_t day_index = final_day_index;
           day_index > final_day_index - max_window_size; day_index--) {
        auto daily_aggregate =
            daily_aggregates->second.by_day_index().find(day_index);
        if (daily_aggregate != daily_aggregates->second.by_day_index().end() &&
            daily_aggregate->second.activity_daily_aggregate()
                    .activity_indicator() == true) {
          last_active_day = day_index;
          break;
        }
      }
    }
    // For each window size, check whether the most recent occurrence of
    // |event_code| was within the window of that size ending on
    // |final_day_index|, and generate an Observation accordingly.
    for (auto window_size : window_sizes) {
      bool was_active = (last_active_day > final_day_index - window_size);
      status = GenerateSingleUniqueActivesObservation(
          metric_ref, &report_aggregates.aggregation_config().report(),
          final_day_index, event_code, was_active, window_size);
      if (status != kOK) {
        return status;
      }
      // Update |history_| with the latest date of Observation generation for
      // this report, event code, and window size.
      (*(*(*history_->mutable_by_report_key())[report_key]
              .mutable_by_event_code())[event_code]
            .mutable_by_window_size())[window_size] = final_day_index;
    }
  }
  return kOK;
}

Status EventAggregator::GenerateSingleUniqueActivesObservation(
    const MetricRef metric_ref, const ReportDefinition* report,
    uint32_t final_day_index, uint32_t event_code, bool was_active,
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

uint32_t EventAggregator::LastGeneratedDayIndex(const std::string& report_key,
                                                uint32_t event_code,
                                                uint32_t window_size) const {
  auto report_history = history_->by_report_key().find(report_key);
  if (report_history == history_->by_report_key().end()) {
    return 0u;
  }
  auto event_code_history =
      report_history->second.by_event_code().find(event_code);
  if (event_code_history == report_history->second.by_event_code().end()) {
    return 0u;
  }
  auto window_size_history =
      event_code_history->second.by_window_size().find(window_size);
  if (window_size_history ==
      event_code_history->second.by_window_size().end()) {
    return 0u;
  }
  return window_size_history->second;
}

}  // namespace logger
}  // namespace cobalt
