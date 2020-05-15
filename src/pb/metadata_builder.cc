// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/pb/metadata_builder.h"

#include <chrono>

#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"
#include "src/registry/window_size.pb.h"

namespace cobalt {

std::unique_ptr<ObservationMetadata> MetadataBuilder::Build(const logger::MetricRef& metric,
                                                            const ReportDefinition& report,
                                                            uint32_t day_index) const {
  auto metadata = std::make_unique<ObservationMetadata>();

  metadata->set_customer_id(metric.project().customer_id());
  metadata->set_project_id(metric.project().project_id());
  metadata->set_metric_id(metric.metric_id());
  metadata->set_report_id(report.id());
  metadata->set_day_index(day_index);

  switch (report.system_profile_selection()) {
    case SystemProfileSelectionPolicy::SELECT_FIRST: {
      std::optional<const SystemProfile*> profile = std::nullopt;
      switch (report.report_type()) {
        case ReportDefinition::FLEETWIDE_OCCURRENCE_COUNTS:
        case ReportDefinition::HOURLY_VALUE_NUMERIC_STATS:
        case ReportDefinition::STRING_HISTOGRAMS:
          // Hourly metrics
          if (current_hour_snapshot_) {
            profile = &current_hour_snapshot_.value();
          }
          break;
        default:
          // Non-hourly
          auto selected_day_index = day_index;
          switch (report.local_aggregation_period()) {
            case WindowSize::WINDOW_1_DAY:
            case WindowSize::WINDOW_7_DAYS:
            case WindowSize::WINDOW_30_DAYS:
              selected_day_index -= report.local_aggregation_period() - 1;
            default:
              // Assume it's the same day
              break;
          }
          switch (metric.metric_definition()->time_zone_policy()) {
            case MetricDefinition::UTC: {
              auto snapshot_map = daily_snapshot_utc_.find(selected_day_index);
              if (snapshot_map != daily_snapshot_utc_.end()) {
                profile = &snapshot_map->second;
              }
            } break;
            case MetricDefinition::LOCAL:
            default: {
              auto snapshot_map = daily_snapshot_local_.find(selected_day_index);
              if (snapshot_map != daily_snapshot_local_.end()) {
                profile = &snapshot_map->second;
              }
            } break;
          }
      }
      if (profile) {
        FilteredSystemProfile(report, *profile.value(), metadata->mutable_system_profile());
      } else {
        // No snapshots made (problem?)
        FilteredSystemProfile(report, metadata->mutable_system_profile());
      }
    } break;
    case SystemProfileSelectionPolicy::SELECT_LAST:
    case SystemProfileSelectionPolicy::SELECT_DEFAULT:
    default:
      FilteredSystemProfile(report, metadata->mutable_system_profile());
      break;
  }

  return metadata;
}

void MetadataBuilder::FilteredSystemProfile(const ReportDefinition& report,
                                            SystemProfile* profile_out) const {
  if (system_data_) {
    FilteredSystemProfile(report, system_data_->system_profile(), profile_out);
  }
}

void MetadataBuilder::FilteredSystemProfile(const ReportDefinition& report,
                                            const SystemProfile& profile_in,
                                            SystemProfile* profile_out) {
  for (const auto& field : report.system_profile_field()) {
    switch (field) {
      case SystemProfileField::OS:
        profile_out->set_os(profile_in.os());
        break;
      case SystemProfileField::ARCH:
        profile_out->set_arch(profile_in.arch());
        break;
      case SystemProfileField::BOARD_NAME:
        profile_out->set_board_name(profile_in.board_name());
        break;
      case SystemProfileField::PRODUCT_NAME:
        profile_out->set_product_name(profile_in.product_name());
        break;
      case SystemProfileField::SYSTEM_VERSION:
        profile_out->set_system_version(profile_in.system_version());
        break;
      case SystemProfileField::CHANNEL:
        profile_out->set_channel(profile_in.channel());
        break;
      case SystemProfileField::REALM:
        profile_out->set_realm(profile_in.realm());
        break;
    }
  }
}

void MetadataBuilder::SetClock(util::SystemClockInterface* system_clock) {
  system_clock_ = system_clock;
  auto current_time_t = std::chrono::system_clock::to_time_t(system_clock_->now());
  auto day_index_local = util::TimeToDayIndex(current_time_t, MetricDefinition::LOCAL);
  auto day_index_utc = util::TimeToDayIndex(current_time_t, MetricDefinition::UTC);

  auto undated = daily_snapshot_local_.find(0);
  auto current = daily_snapshot_local_.find(day_index_local);
  if (undated != daily_snapshot_local_.end() && current == daily_snapshot_local_.end()) {
    daily_snapshot_local_[day_index_local] = undated->second;
  }

  undated = daily_snapshot_utc_.find(0);
  current = daily_snapshot_utc_.find(day_index_utc);
  if (undated != daily_snapshot_utc_.end() && current == daily_snapshot_utc_.end()) {
    daily_snapshot_utc_[day_index_utc] = undated->second;
  }
}
void MetadataBuilder::SnapshotSystemData(const MetricDefinition& metric,
                                         const ReportDefinition& report) {
  SystemProfile profile;
  if (system_data_) {
    profile.CopyFrom(system_data_->system_profile());
  }

  switch (report.report_type()) {
    case ReportDefinition::FLEETWIDE_OCCURRENCE_COUNTS:
    case ReportDefinition::HOURLY_VALUE_NUMERIC_STATS:
    case ReportDefinition::STRING_HISTOGRAMS:
      // Hourly metrics
      if (!current_hour_snapshot_) {
        current_hour_snapshot_ = std::move(profile);
      }
      break;
    default: {
      // Non-hourly
      uint32_t day_index = 0;
      if (system_clock_) {
        auto current_time_t = std::chrono::system_clock::to_time_t(system_clock_->now());
        day_index = util::TimeToDayIndex(current_time_t, metric.time_zone_policy());
      }

      switch (metric.time_zone_policy()) {
        case MetricDefinition::UTC:
          if (daily_snapshot_utc_.find(day_index) == daily_snapshot_utc_.end()) {
            daily_snapshot_utc_[day_index] = std::move(profile);
          }
          break;
        case MetricDefinition::LOCAL:
        default:
          if (daily_snapshot_local_.find(day_index) == daily_snapshot_local_.end()) {
            daily_snapshot_local_[day_index] = std::move(profile);
          }
          break;
      }
    } break;
  }
}

}  // namespace cobalt
