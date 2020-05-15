// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PB_METADATA_BUILDER_H_
#define COBALT_SRC_PB_METADATA_BUILDER_H_

#include "src/lib/util/clock.h"
#include "src/lib/util/file_system.h"
#include "src/logger/project_context.h"
#include "src/pb/observation_batch.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"
#include "src/system_data/system_data.h"

namespace cobalt {

class MetadataBuilder {
 public:
  explicit MetadataBuilder(const system_data::SystemDataInterface *system_data,
                           const std::string &system_profile_cache_dir, util::FileSystem *fs)
      : system_data_(system_data), system_profile_cache_dir_(system_profile_cache_dir), fs_(fs) {}

  [[nodiscard]] std::unique_ptr<ObservationMetadata> Build(const logger::MetricRef &metric,
                                                           const ReportDefinition &report,
                                                           uint32_t day_index) const;

  void SetClock(util::SystemClockInterface *system_clock);
  void ClearHourlySnapshots();
  void SnapshotSystemData(const MetricDefinition &metric, const ReportDefinition &report);

 private:
  void FilteredSystemProfile(const ReportDefinition &report, SystemProfile *profile_out) const;

  static void FilteredSystemProfile(const ReportDefinition &report, const SystemProfile &profile_in,
                                    SystemProfile *profile_out);

  std::optional<SystemProfile> current_hour_snapshot_;
  std::map<uint32_t, SystemProfile> daily_snapshot_utc_;
  std::map<uint32_t, SystemProfile> daily_snapshot_local_;

  const system_data::SystemDataInterface *system_data_;
  const std::string system_profile_cache_dir_;
  util::FileSystem *fs_;
  util::SystemClockInterface *system_clock_;
};

}  // namespace cobalt

#endif  // COBALT_SRC_PB_METADATA_BUILDER_H_
