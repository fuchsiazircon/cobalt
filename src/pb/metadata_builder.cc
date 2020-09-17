// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/pb/metadata_builder.h"

#include <chrono>

#include "google/protobuf/repeated_field.h"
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
  system_data_->OnChange([this]() { SnapshotSystemData(); });
  if (!validated_clock_) {
    owned_clock_ =
        std::make_unique<util::AlwaysAccurateClock>(std::make_unique<util::SystemClock>());
    validated_clock_ = owned_clock_.get();
  }
  history_store_.Read(&system_profile_history_);
}

std::optional<const SystemProfile*> MetadataBuilder::FindProfile(
    const std::function<bool(const SystemProfileSnapshot&)>& comparator) const {
  std::optional<const SystemProfile*> profile = std::nullopt;
  for (auto it = system_profile_history_.snapshots().rbegin();
       it != system_profile_history_.snapshots().rend(); ++it) {
    if (comparator(*it)) {
      profile = &it->system_profile();
    } else if (profile != std::nullopt) {
      break;
    }
  }

  return profile;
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
          profile = FindProfile([metric, hour_id](const SystemProfileSnapshot& snapshot) {
            switch (metric.metric_definition()->time_zone_policy()) {
              case MetricDefinition::LOCAL:
                return snapshot.hour_id_local() == hour_id;
              case MetricDefinition::UTC:
              default:
                return snapshot.hour_id_utc() == hour_id;
            }
          });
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
          profile =
              FindProfile([metric, selected_day_index](const SystemProfileSnapshot& snapshot) {
                switch (metric.metric_definition()->time_zone_policy()) {
                  case MetricDefinition::LOCAL:
                    return snapshot.day_index_local() == selected_day_index;
                  case MetricDefinition::UTC:
                  default:
                    return snapshot.day_index_utc() == selected_day_index;
                }
              });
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

void MetadataBuilder::SnapshotSystemData() {
  if (!system_data_) {
    // If there is no valid system_data_, we can do nothing.
    return;
  }

  std::optional<std::chrono::system_clock::time_point> now = validated_clock_->now();
  if (!now) {
    // The system clock is not accurate, we will wait for this method to be called again by
    // `CobaltService::SystemClockIsAccurate`
    return;
  }

  if (system_profile_history_.snapshots_size() > 0 &&
      system_profile_history_.snapshots().rbegin()->SerializeAsString() ==
          system_data_->system_profile().SerializeAsString()) {
    // The most recent snapshot is the same as the current system_profile. No need to snapshot
    // again.
    return;
  }

  SystemProfileSnapshot* snapshot = system_profile_history_.add_snapshots();
  snapshot->mutable_system_profile()->CopyFrom(system_data_->system_profile());

  util::TimeInfo utc = util::TimeInfo::FromTimePoint(*now, MetricDefinition::UTC);
  util::TimeInfo local = util::TimeInfo::FromTimePoint(*now, MetricDefinition::LOCAL);

  snapshot->set_day_index_utc(utc.day_index);
  snapshot->set_day_index_local(local.day_index);

  snapshot->set_hour_id_utc(utc.hour_id);
  snapshot->set_hour_id_local(local.hour_id);

  snapshot->set_timestamp(util::ToUnixSeconds(*now));

  WriteHistory();
}

void MetadataBuilder::WriteHistory() { history_store_.Write(system_profile_history_); }

void MetadataBuilder::CleanupBefore(std::chrono::hours hours_ago) {
  std::optional<std::chrono::system_clock::time_point> now = validated_clock_->now();
  if (!now) {
    // Without an accurate clock, cleanup is impossible.
    return;
  }

  std::chrono::system_clock::time_point delete_before = *now - hours_ago;
  uint32_t delete_before_timestamp = util::ToUnixSeconds(delete_before);

  google::protobuf::RepeatedPtrField<SystemProfileSnapshot> kept_snapshots;
  for (auto& snapshot : *system_profile_history_.mutable_snapshots()) {
    if (snapshot.timestamp() >= delete_before_timestamp) {
      kept_snapshots.Add()->Swap(&snapshot);
    }
  }

  system_profile_history_.mutable_snapshots()->Swap(&kept_snapshots);

  WriteHistory();
}

}  // namespace cobalt
