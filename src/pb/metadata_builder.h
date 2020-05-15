// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PB_METADATA_BUILDER_H_
#define COBALT_SRC_PB_METADATA_BUILDER_H_

#include "src/lib/util/clock.h"
#include "src/logger/project_context.h"
#include "src/pb/observation_batch.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"
#include "src/system_data/system_data.h"

namespace cobalt {

class MetadataBuilder {
 public:
  explicit MetadataBuilder(const system_data::SystemDataInterface *system_data)
      : system_data_(system_data) {}

  [[nodiscard]] std::unique_ptr<ObservationMetadata> Build(const logger::MetricRef &metric,
                                                           const ReportDefinition &report,
                                                           uint32_t day_index) const;

  void SetClock(util::SystemClockInterface *system_clock);
  void ClearHourlySnapshots();
  void SnapshotSystemData(const MetricDefinition &metric, const ReportDefinition &report);

 private:
  struct SystemProfileSnapshot {
    explicit SystemProfileSnapshot(SystemProfile *profile) { first.Swap(profile); }

    SystemProfile first;
    std::map<std::string, std::tuple<SystemProfile, int32_t>> seen_profiles;

    void Add(SystemProfile *profile);
    void Merge(SystemProfileSnapshot &&other);
  };

  void FilteredSystemProfile(const ReportDefinition &report, SystemProfile *profile_out) const;

  using SnapshotMap = std::map<std::set<SystemProfileField>, SystemProfileSnapshot>;
  void AddSnapshotToMap(const ReportDefinition &report, SnapshotMap *map);
  static std::optional<const SystemProfileSnapshot *> FindSnapshot(const ReportDefinition &report,
                                                                   const SnapshotMap &map);

  SnapshotMap current_hour_snapshots_;
  std::map<uint32_t, SnapshotMap> daily_snapshots_utc_;
  std::map<uint32_t, SnapshotMap> daily_snapshots_local_;

  const system_data::SystemDataInterface *system_data_;
  util::SystemClockInterface *system_clock_;
};

}  // namespace cobalt

#endif  // COBALT_SRC_PB_METADATA_BUILDER_H_
