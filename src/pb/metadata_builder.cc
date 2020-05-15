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

  std::set<SystemProfileField> selected_fields;
  for (const auto& field : report.system_profile_field()) {
    selected_fields.insert(SystemProfileField(field));
  }
  switch (report.system_profile_selection()) {
    case SystemProfileSelectionPolicy::SELECT_FIRST: {
      std::optional<const SystemProfileSnapshot*> snapshot = std::nullopt;
      switch (report.report_type()) {
        case ReportDefinition::FLEETWIDE_OCCURRENCE_COUNTS:
        case ReportDefinition::HOURLY_VALUE_NUMERIC_STATS:
        case ReportDefinition::STRING_HISTOGRAMS:
          // Hourly metrics
          snapshot = MetadataBuilder::FindSnapshot(report, current_hour_snapshots_);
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
              auto snapshot_map = daily_snapshots_utc_.find(selected_day_index);
              if (snapshot_map != daily_snapshots_utc_.end()) {
                snapshot = MetadataBuilder::FindSnapshot(report, snapshot_map->second);
              }
            } break;
            case MetricDefinition::LOCAL:
            default: {
              auto snapshot_map = daily_snapshots_local_.find(selected_day_index);
              if (snapshot_map != daily_snapshots_local_.end()) {
                snapshot = MetadataBuilder::FindSnapshot(report, snapshot_map->second);
              }
            } break;
          }
      }
      if (snapshot) {
        metadata->mutable_system_profile()->CopyFrom(snapshot.value()->first);
      } else {
        // No snapshots made (problem?)
        FilteredSystemProfile(report, metadata->mutable_system_profile());
      }
    } break;
    case SystemProfileSelectionPolicy::SELECT_MOST_COMMON:
      break;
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
    const auto& profile = system_data_->system_profile();
    for (const auto& field : report.system_profile_field()) {
      switch (field) {
        case SystemProfileField::OS:
          profile_out->set_os(profile.os());
          break;
        case SystemProfileField::ARCH:
          profile_out->set_arch(profile.arch());
          break;
        case SystemProfileField::BOARD_NAME:
          profile_out->set_board_name(profile.board_name());
          break;
        case SystemProfileField::PRODUCT_NAME:
          profile_out->set_product_name(profile.product_name());
          break;
        case SystemProfileField::SYSTEM_VERSION:
          profile_out->set_system_version(profile.system_version());
          break;
        case SystemProfileField::CHANNEL:
          profile_out->set_channel(profile.channel());
          break;
        case SystemProfileField::REALM:
          profile_out->set_realm(profile.realm());
          break;
      }
    }
  }
}

void MetadataBuilder::AddSnapshotToMap(const ReportDefinition& report, SnapshotMap* map) {
  std::set<SystemProfileField> selected_fields;
  for (const auto& field : report.system_profile_field()) {
    selected_fields.insert(SystemProfileField(field));
  }

  SystemProfile profile;
  FilteredSystemProfile(report, &profile);

  auto selection = map->find(selected_fields);
  if (selection != map->end()) {
    selection->second.Add(&profile);
  } else {
    map->insert({selected_fields, SystemProfileSnapshot(&profile)});
  }
}

std::optional<const MetadataBuilder::SystemProfileSnapshot*> MetadataBuilder::FindSnapshot(
    const ReportDefinition& report, const SnapshotMap& map) {
  std::set<SystemProfileField> selected_fields;
  for (const auto& field : report.system_profile_field()) {
    selected_fields.insert(SystemProfileField(field));
  }

  auto selection = map.find(selected_fields);
  if (selection != map.end()) {
    return &selection->second;
  }

  return std::nullopt;
}

void MetadataBuilder::SetClock(util::SystemClockInterface* system_clock) {
  system_clock_ = system_clock;
  auto current_time_t = std::chrono::system_clock::to_time_t(system_clock_->now());
  auto day_index_local = util::TimeToDayIndex(current_time_t, MetricDefinition::LOCAL);
  auto day_index_utc = util::TimeToDayIndex(current_time_t, MetricDefinition::UTC);

  auto undated = daily_snapshots_local_.find(0);
  auto* current = &daily_snapshots_local_[day_index_local];
  if (undated != daily_snapshots_local_.end()) {
    for (auto snapshot : undated->second) {
      auto current_snapshots = current->find(snapshot.first);
      if (current_snapshots != current->end()) {
        current_snapshots->second.Merge(std::move(snapshot.second));
      } else {
        current->insert(snapshot);
      }
    }
  }

  undated = daily_snapshots_utc_.find(0);
  current = &daily_snapshots_utc_[day_index_utc];
  if (undated != daily_snapshots_utc_.end()) {
    for (auto snapshot : undated->second) {
      auto current_snapshots = current->find(snapshot.first);
      if (current_snapshots != current->end()) {
        current_snapshots->second.Merge(std::move(snapshot.second));
      } else {
        current->insert(snapshot);
      }
    }
  }
}
void MetadataBuilder::SnapshotSystemData(const MetricDefinition& metric,
                                         const ReportDefinition& report) {
  std::set<SystemProfileField> selected_fields;
  for (const auto& field : report.system_profile_field()) {
    selected_fields.insert(SystemProfileField(field));
  }

  SystemProfile profile;
  FilteredSystemProfile(report, &profile);

  switch (report.report_type()) {
    case ReportDefinition::FLEETWIDE_OCCURRENCE_COUNTS:
    case ReportDefinition::HOURLY_VALUE_NUMERIC_STATS:
    case ReportDefinition::STRING_HISTOGRAMS:
      // Hourly metrics
      AddSnapshotToMap(report, &current_hour_snapshots_);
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
          AddSnapshotToMap(report, &daily_snapshots_utc_[day_index]);
          break;
        case MetricDefinition::LOCAL:
        default:
          AddSnapshotToMap(report, &daily_snapshots_local_[day_index]);
          break;
      }
    } break;
  }
}

void MetadataBuilder::SystemProfileSnapshot::Add(SystemProfile* profile) {
  std::string profile_str = profile->SerializeAsString();

  auto seen_profile = seen_profiles.find(profile_str);
  if (seen_profile != seen_profiles.end()) {
    std::get<1>(seen_profile->second) += 1;
  } else {
    auto tuple = std::make_tuple(SystemProfile(), 1);
    std::get<0>(tuple).Swap(profile);
    seen_profiles.insert({profile_str, std::move(tuple)});
  }
}

void MetadataBuilder::SystemProfileSnapshot::Merge(SystemProfileSnapshot&& other) {
  // Assume we already have the earliest first.

  // Merge seen profiles
  for (auto seen : other.seen_profiles) {
    auto already_seen = seen_profiles.find(seen.first);
    if (already_seen != seen_profiles.end()) {
      std::get<1>(already_seen->second) += std::get<1>(seen.second);
    } else {
      seen_profiles.insert(std::move(seen));
    }
  }
}

}  // namespace cobalt
