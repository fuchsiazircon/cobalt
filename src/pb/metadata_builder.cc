// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/pb/metadata_builder.h"

#include <chrono>

#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/logging.h"
#include "src/pb/system_data_history.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"
#include "src/registry/window_size.pb.h"
#include "src/system_data/system_data.h"

namespace cobalt {

MetadataBuilder::MetadataBuilder(system_data::SystemDataInterface* system_data,
                                 util::ValidatedClockInterface* validated_clock,
                                 std::string system_profile_cache_dir, util::FileSystem* fs)
    : system_data_(system_data),
      validated_clock_(validated_clock),
      history_store_(std::move(system_profile_cache_dir), fs) {
  if (!validated_clock_) {
    owned_clock_ =
        std::make_unique<util::AlwaysAccurateClock>(std::make_unique<util::SystemClock>());
    validated_clock_ = owned_clock_.get();
  }
}

std::optional<const SystemProfile*> GetFirstProfile(
    uint32_t index, const google::protobuf::Map<uint32_t, SeenProfiles>& seen_profiles) {
  auto snapshot_map = seen_profiles.find(index);
  if (snapshot_map != seen_profiles.end()) {
    return &snapshot_map->second.first();
  }

  return std::nullopt;
}

MetadataBuilder::MetadataBuilder(system_data::SystemDataInterface* system_data,
                                 util::ValidatedClockInterface* validated_clock,
                                 std::string system_profile_cache_dir, util::FileSystem* fs)
    : system_data_(system_data),
      validated_clock_(validated_clock),
      history_store_(std::move(system_profile_cache_dir), fs) {
  system_data_->OnChange([this]() { SnapshotSystemData(); });
  if (!validated_clock_) {
    owned_clock_ =
        std::make_unique<util::AlwaysAccurateClock>(std::make_unique<util::SystemClock>());
    validated_clock_ = owned_clock_.get();
  }
  history_store_.Read(&system_profile_history_);
}

std::unique_ptr<ObservationMetadata> MetadataBuilder::Build(const logger::MetricRef& metric,
                                                            const ReportDefinition& report,
                                                            uint32_t day_index,
                                                            uint32_t hour_id) const {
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
        case ReportDefinition::HOURLY_VALUE_HISTOGRAMS:
        case ReportDefinition::STRING_COUNTS:
          // Hourly Metrics
          switch (metric.metric_definition()->time_zone_policy()) {
            case MetricDefinition::LOCAL:
              profile = GetFirstProfile(hour_id, system_profile_history_.hourly_local());
              break;
            case MetricDefinition::UTC:
            default:
              profile = GetFirstProfile(hour_id, system_profile_history_.hourly_utc());
              break;
          }
          break;
        default:
          // Non-hourly
          auto selected_day_index = day_index;
          switch (report.local_aggregation_period()) {
            case WindowSize::UNSET:
              LOG(ERROR) << "Expected window size for daily metric. Defaulting to same day.";
              break;
            default:
              selected_day_index -= report.local_aggregation_period() - 1;
              break;
          }
          switch (metric.metric_definition()->time_zone_policy()) {
            case MetricDefinition::LOCAL:
              profile = GetFirstProfile(selected_day_index, system_profile_history_.daily_local());
              break;
            case MetricDefinition::UTC:
            default:
              profile = GetFirstProfile(selected_day_index, system_profile_history_.daily_utc());
              break;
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
}  // namespace cobalt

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

bool AddProfile(uint32_t index, google::protobuf::Map<uint32_t, SeenProfiles>* map,
                const SystemProfile& profile) {
  if (map->find(index) == map->end()) {
    (*map)[index].mutable_first()->CopyFrom(profile);
    return true;
  }
  return false;
}

void MetadataBuilder::SnapshotSystemData() {
  std::optional<std::chrono::system_clock::time_point> now = validated_clock_->now();
  if (!now) {
    return;
  }

  SystemProfile profile;
  if (system_data_) {
    profile.CopyFrom(system_data_->system_profile());
  }

  bool wrote_day = false;
  bool wrote_hour = false;

  switch (time_zone) {
    case MetricDefinition::LOCAL:
      wrote_day = AddProfile(day_index, system_profile_history_.mutable_daily_local(), profile);
      wrote_hour = AddProfile(hour_id, system_profile_history_.mutable_hourly_local(), profile);
      break;
    case MetricDefinition::UTC:
    default:
      wrote_day = AddProfile(day_index, system_profile_history_.mutable_daily_utc(), profile);
      wrote_hour = AddProfile(hour_id, system_profile_history_.mutable_hourly_utc(), profile);
      break;
  }

  if (wrote_day || wrote_hour) {
    WriteHistory();
  }

  GetFirstProfile(hour_id, system_profile_history_.hourly_utc());
}

void MetadataBuilder::WriteHistory() { history_store_.Write(system_profile_history_); }

void CleanupMap(uint32_t delete_before, google::protobuf::Map<uint32_t, SeenProfiles>* map) {
  std::vector<uint32_t> to_delete;
  for (auto [index, _] : *map) {
    if (index < delete_before) {
      to_delete.push_back(index);
    }
  }
  for (auto index : to_delete) {
    map->erase(index);
  }
}

void MetadataBuilder::CleanupBefore(uint32_t utc_day_index, uint32_t local_day_index,
                                    uint32_t utc_hour_id, uint32_t local_hour_id) {
  CleanupMap(utc_day_index, system_profile_history_.mutable_daily_utc());
  CleanupMap(local_day_index, system_profile_history_.mutable_daily_local());
  CleanupMap(utc_hour_id, system_profile_history_.mutable_hourly_utc());
  CleanupMap(local_hour_id, system_profile_history_.mutable_hourly_local());
}

}  // namespace cobalt
