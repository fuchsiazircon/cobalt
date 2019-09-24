// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "src/algorithms/rappor/rappor_config_helper.h"
#include "src/lib/util/datetime_util.h"
#include "src/lib/util/proto_util.h"
#include "src/lib/util/status.h"
#include "src/local_aggregation/event_aggregator.h"
#include "src/logger/project_context.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/packed_event_codes.h"

namespace cobalt {

using google::protobuf::RepeatedField;
using rappor::RapporConfigHelper;
using util::ConsistentProtoStore;
using util::SerializeToBase64;
using util::StatusCode;
using util::SteadyClock;
using util::TimeToDayIndex;

namespace logger {

Status ObservationGenerator::ObservationGenerator(uint32_t final_day_index_utc,
                                                  uint32_t final_day_index_local)
    : final_day_index_local_(final_day_index_local), final_day_index_utc_(final_day_index_utc) {
  if (final_day_index_local == 0u) {
    final_day_index_local_ = final_day_index_utc;
  }

  CHECK_LT(final_day_index_utc_, UINT32_MAX);
  CHECK_LT(final_day_index_local_, UINT32_MAX);
  CHECK_GE(final_day_index_utc_, kMaxAllowedAggregationWindowSize + backfill_days_);
  CHECK_GE(final_day_index_local_, kMaxAllowedAggregationWindowSize + backfill_days_);
}

// Lock, copy the LocalAggregateStore, and release the lock. Use the copy to
// generate observations.
Status ObservationGenerator::GenerateObservations() {
  auto local_aggregate_store = CopyLocalAggregateStore();

  for (auto& [report_key, report_aggregates] : local_aggregate_store.by_report_key()) {
    const auto& metric = report_aggregates.aggregation_config().metric();
    const auto& project = report_aggregates.aggregation_config().project();
    const auto& report = report_aggregates.aggregation_config().report();

    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED: {
        switch (report.report_type()) {
          case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
            auto status = GenerateUniqueActivesObservationsForReport(MetricRef(&project, &metric),
                                                                     report_key, report_aggregates);
            if (status != kOK) {
              return status;
            }
            break;
          }
          default:
            continue;
        }
        break;
      }
      case MetricDefinition::EVENT_COUNT:
      case MetricDefinition::ELAPSED_TIME:
      case MetricDefinition::FRAME_RATE:
      case MetricDefinition::MEMORY_USAGE: {
        switch (config.report().report_type()) {
          case ReportDefinition::PER_DEVICE_NUMERIC_STATS:
          case ReportDefinition::PER_DEVICE_HISTOGRAM: {
            auto status = GenerateObsFromNumericAggregatesForReport(
                MetricRef(&project, &metric), report_key, report_aggregates, final_day_index);
            if (status != kOK) {
              return status;
            }
            break;
          }
          default:
            continue;
        }
        break;
      }
      default:
        continue;
    }
  }
}

std::tuple<uint32_t, uint32_t> ObservationGenerator::GetFinalDayIndex(
    const MetricDefinition& metric_definition) {
  uint32_t backfill_window_end;
  switch (metric_definition.time_zone_policy()) {
    case MetricDefinition::UTC: {
      backfill_window_end = final_day_index_utc_;
    }
    case MetricDefinition::LOCAL: {
      backfill_window_end = final_day_index_local_;
    }
    default:
      LOG_FIRST_N(ERROR, 10) << "The TimeZonePolicy of this MetricDefinition is invalid.";
  }

  auto backfill_period_start = uint32_t(backfill_window_end - backfill_days_);
  return std::tuple(backfill_window_start, backfill_window_end);
}

Status ObservationGenerator::Validate(const AggregationConfig& config,
                                      uint32_t backfill_window_start,
                                      uint32_t backfill_window_end) {
  if (backfill_index_end < backfill_days_ || backfill_index_start < 0) {
    return kInvalidArguments;
  }

  if (config.window_size_size() == 0u) {
    LOG_FIRST_N(ERROR, 10) << "This ReportDefinition has no window_size.";
    return kInvalidArguments;
  }

  uint32_t max_window_size = config.window_size(config.window_size_size() - 1);
  if (max_window_size == 0u || max_window_size > final_day_indexbackfill_index_end) {
    LOG_FIRST_N(ERROR, 10) << "The maximum window size " << max_window_size
                           << " of this ReportDefinition is out of range.";
    return kInvalidArguments;
  }

  return kOK;
}

////////// GenerateUniqueActivesObservationsForReport and helper methods ////////////////

namespace {

// Given the set of daily aggregates for a fixed event code, and the size and
// end date of an aggregation window, returns the first day index within that
// window on which the event code occurred. Returns 0 if the event code did
// not occur within the window.
uint32_t FirstActiveDayIndexInWindow(const DailyAggregates& daily_aggregates,
                                     uint32_t obs_day_index, uint32_t window_size) {
  for (uint32_t day_index = obs_day_index - window_size + 1; day_index <= obs_day_index;
       day_index++) {
    auto day_aggregate = daily_aggregates.by_day_index().find(day_index);
    if (day_aggregate != daily_aggregates.by_day_index().end() &&
        day_aggregate->second.activity_daily_aggregate().activity_indicator()) {
      return day_index;
    }
  }
  return 0u;
}

// Given the day index of an event occurrence and the size and end date
// of an aggregation window, returns true if the occurrence falls within
// the window and false if not.
bool IsActivityInWindow(uint32_t active_day_index, uint32_t obs_day_index, uint32_t window_size) {
  return (active_day_index <= obs_day_index && active_day_index > obs_day_index - window_size);
}

}  // namespace

Status EventAggregator::EncodeAndWriteUniqueActivesObservation(
    const MetricRef metric_ref, const ReportDefinition* report, uint32_t obs_day_index,
    uint32_t event_code, uint32_t window_size, bool was_active) const {
  auto encoder_result = encoder_->EncodeUniqueActivesObservation(
      metric_ref, report, obs_day_index, event_code, was_active, window_size);

  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }

  if (encoder_result.observation == nullptr || encoder_result.metadata == nullptr) {
    LOG(ERROR) << "Failed to encode UniqueActivesObservation";
    return kOther;
  }

  auto writer_status = observation_writer_->WriteObservation(*encoder_result.observation,
                                                             std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

Status EventAggregator::GenerateSinglePerDeviceNumericObservation(
    const MetricRef metric_ref, const ReportDefinition* report, uint32_t obs_day_index,
    const std::string& component, uint32_t event_code, uint32_t window_size, int64_t value) const {
  Encoder::Result encoder_result = encoder_->EncodePerDeviceNumericObservation(
      metric_ref, report, obs_day_index, component, UnpackEventCodesProto(event_code), value,
      window_size);
  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  if (encoder_result.observation == nullptr || encoder_result.metadata == nullptr) {
    LOG(ERROR) << "Failed to encode PerDeviceNumericObservation";
    return kOther;
  }

  const auto& writer_status = observation_writer_->WriteObservation(
      *encoder_result.observation, std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

Status EventAggregator::GenerateSinglePerDeviceHistogramObservation(
    const MetricRef metric_ref, const ReportDefinition* report, uint32_t obs_day_index,
    const std::string& component, uint32_t event_code, uint32_t /*window_size*/,
    int64_t value) const {
  Encoder::Result encoder_result = encoder_->EncodePerDeviceHistogramObservation(
      metric_ref, report, obs_day_index, component, UnpackEventCodesProto(event_code), value);

  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  if (encoder_result.observation == nullptr || encoder_result.metadata == nullptr) {
    LOG(ERROR) << "Failed to encode PerDeviceNumericObservation";
    return kOther;
  }

  const auto& writer_status = observation_writer_->WriteObservation(
      *encoder_result.observation, std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

Status EventAggregator::GenerateSingleReportParticipationObservation(const MetricRef metric_ref,
                                                                     const ReportDefinition* report,
                                                                     uint32_t obs_day_index) const {
  auto encoder_result =
      encoder_->EncodeReportParticipationObservation(metric_ref, report, obs_day_index);
  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  if (encoder_result.observation == nullptr || encoder_result.metadata == nullptr) {
    LOG(ERROR) << "Failed to encode ReportParticipationObservation";
    return kOther;
  }

  const auto& writer_status = observation_writer_->WriteObservation(
      *encoder_result.observation, std::move(encoder_result.metadata));
  if (writer_status != kOK) {
    return writer_status;
  }
  return kOK;
}

Status EventAggregator::GenerateUniqueActivesObservationsForReport(
    const MetricRef metric_ref, const std::string& report_key,
    const ReportAggregates& report_aggregates) {
  auto [backfill_window_start, backfill_window_end] = GetBackfillWindow(config.metric());

  auto status = Validate(config, backfill_window_start, backfill_window_end);
  if (status != kOK) {
    return status;
  }

  for (uint32_t event_code = 0;
       event_code < RapporConfigHelper::BasicRapporNumCategories(config.metric()); event_code++) {
    // GET_PER_DAY_INDEX_IS_ACTIVE
    auto daily_aggregates =
        report_aggregates.unique_actives_aggregates().by_event_code().find(event_code);
    bool event_code_exists =
        (daily_aggregates != report_aggregates.unique_actives_aggregates().by_event_code().end());

    for (uint32_t window_size : report_aggregates.aggregation_config().report().window_size()) {
      // IS_VALID
      if (window_size > kMaxAllowedAggregationWindowSize) {
        LOG(WARNING) << "GenerateUniqueActivesObservationsForReport ignoring a window "
                        "size exceeding the maximum allowed value";
        continue;
      }

      auto window_start = std::max(GetLastUsedDayIndex(report_key, event_code, window_size) + 1,
                                   backfill_window_start);

      // The latest day index on which |event_type| is known to have
      // occurred, so far. This value will be updated as we search
      // forward from the earliest day index belonging to a window of
      // interest.
      uint32_t active_day_index = 0u;
      for (uint32_t obs_day_index = window_start; obs_day_index <= backfill_window_end;
           obs_day_index++) {
        // MAKE_OBSERVATION
        bool was_active = false;
        if (event_code_exists) {
          if (IsActivityInWindow(active_day_index, obs_day_index, window_size)) {
            was_active = true;
          } else {
            active_day_index =
                FirstActiveDayIndexInWindow(daily_aggregates->second, obs_day_index, window_size);
            was_active = IsActivityInWindow(active_day_index, obs_day_index, window_size);
          }
        }
        auto status = EncodeAndWriteUniqueActivesObservation(
            metric_ref, &report_aggregates.aggregation_config().report(), obs_day_index, event_code,
            window_size, was_active);
        if (status != kOK) {
          return status;
        }

        SetLastUsedDayIndex(report_key, event_code, window_size, /*component*/ "", obs_day_index);
      }
    }
  }
  return kOK;
}

Status EventAggregator::GenerateObsFromNumericAggregatesForReport(
    const MetricRef metric_ref, const std::string& report_key,
    const ReportAggregates& report_aggregates, uint32_t final_day_index) {
  auto [backfill_window_start, backfill_window_end] = GetBackfillWindow(config.metric());

  auto status = Validate(config, backfill_window_start, backfill_window_end);
  if (status != kOK) {
    return status;
  }

  // Generate any necessary PerDeviceNumericObservations for this report.
  for (const auto& [component, val] : report_aggregates.numeric_aggregates().by_component()) {
    for (const auto& [event_code, event_code_aggregates] : val.by_event_code()) {
      // Populate a helper map keyed by day indices which belong to the range
      // [|backfill_period_start|, |final_day_index|]. The value at a day
      // index is the list of window sizes, in increasing order, for which an
      // Observation should be generated for that day index.
      std::map<uint32_t, std::vector<uint32_t>> window_sizes_by_obs_day;
      for (auto window_size : report_aggregates.aggregation_config().window_size()) {
        auto last_gen = GetLastUsedDayIndex(report_key, event_code, window_size, component);
        auto first_day_index = std::max(last_gen + 1, backfill_period_start);

        for (auto obs_day_index = first_day_index; obs_day_index <= final_day_index;
             obs_day_index++) {
          window_sizes_by_obs_day[obs_day_index].push_back(window_size);
        }
      }
      // Iterate over the day indices |obs_day_index| for which we might need
      // to generate an Observation. For each day index, generate an
      // Observation for each needed window size.
      //
      // More precisely, for each needed window size, iterate over the days
      // within that window. If at least one numeric event was logged during the
      // window, compute the aggregate of the numeric values over the window and
      // generate a PerDeviceNumericObservation. Whether or not a numeric event
      // was found, update the AggregatedObservationHistory for this report,
      // component, event code, and window size with |obs_day_index| as the most
      // recent date of Observation generation. This reflects the fact that all
      // needed Observations were generated for the window ending on that date.
      for (auto obs_day_index = backfill_period_start; obs_day_index <= final_day_index;
           obs_day_index++) {
        const auto& window_sizes = window_sizes_by_obs_day.find(obs_day_index);
        if (window_sizes == window_sizes_by_obs_day.end()) {
          continue;
        }
        bool found_value_for_window = false;
        int64_t window_aggregate = 0;
        uint32_t num_days = 0;
        for (auto window_size : window_sizes->second) {
          while (num_days < window_size) {
            bool found_value_for_day = false;
            const auto& day_aggregates =
                event_code_aggregates.by_day_index().find(obs_day_index - num_days);
            if (day_aggregates != event_code_aggregates.by_day_index().end()) {
              found_value_for_day = true;
            }

            aggregate_store_->UpdateNumericEvent(report_key, day_index, component, event_code,
                                                 value);

            num_days++;
          }
          if (found_value_for_window) {
            Status status;
            const ReportDefinition* report = &report_aggregates.aggregation_config().report();
            switch (report->report_type()) {
              case ReportDefinition::PER_DEVICE_NUMERIC_STATS: {
                status = GenerateSinglePerDeviceNumericObservation(
                    metric_ref, report, obs_day_index, component, event_code, window_size,
                    window_aggregate);
                break;
              }
              case ReportDefinition::PER_DEVICE_HISTOGRAM: {
                auto status = GenerateSinglePerDeviceHistogramObservation(
                    metric_ref, report, obs_day_index, component, event_code, window_size,
                    window_aggregate);
                if (status != kOK) {
                  return status;
                }
              }
              default:
                LOG(ERROR) << "Unexpected report type " << report->report_type();
                return kInvalidArguments;
            }
          }

          SetLastUsedDayIndex(report_key, event_code, window_size, component, obs_day_index);
        }
      }
    }
  }

  // Generate any necessary ReportParticipationObservations for this report.
  auto participation_last_gen = GetLastUsedReportParticipationDayIndex(report_key);
  auto participation_first_day_index = std::max(participation_last_gen + 1, backfill_period_start);

  for (auto obs_day_index = participation_first_day_index; obs_day_index <= final_day_index;
       obs_day_index++) {
    GenerateSingleReportParticipationObservation(
        metric_ref, &report_aggregates.aggregation_config().report(), obs_day_index);
    SetLastUsedReportParticipationDayIndex(report_key, obs_day_index);
  }
  return kOK;
}

}  // namespace logger
}  // namespace cobalt
