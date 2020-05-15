// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/pb/metadata_builder.h"

#include <chrono>

#include "absl/strings/str_cat.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/lib/util/posix_file_system.h"
#include "src/lib/util/testing/test_with_files.h"
#include "src/logging.h"
#include "src/registry/report_definition.pb.h"
#include "src/system_data/fake_system_data.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

class MetadataBuilderTest : public util::testing::TestWithFiles {};

TEST_F(MetadataBuilderTest, CollectsAsExpected) {
  util::PosixFileSystem fs;
  system_data::FakeSystemData system_data;
  MetadataBuilder builder(&system_data, system_data_cache_path(), &fs);

  util::IncrementingSystemClock clock(std::chrono::hours(1));
  auto current_time_t = std::chrono::system_clock::to_time_t(clock.peek_now());
  auto start_day_index = util::TimeToDayIndex(current_time_t, MetricDefinition::UTC);
  LOG(INFO) << "Start day index: " << start_day_index;

  builder.SetClock(&clock);

  Project proj;
  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::UTC);
  ReportDefinition report;
  report.set_system_profile_selection(SystemProfileSelectionPolicy::SELECT_FIRST);
  report.set_local_aggregation_period(WindowSize::WINDOW_1_DAY);
  report.add_system_profile_field(SystemProfileField::SYSTEM_VERSION);
  for (int i = 0; i < 24 * 7; i++) {
    system_data.SetVersion(absl::StrCat("Version ", i + 1));
    builder.SnapshotSystemData(metric, report);
  }

  logger::MetricRef metric_ref(&proj, &metric);
  auto metadata = builder.Build(metric_ref, report, start_day_index);
  ASSERT_EQ(metadata->system_profile().system_version(), "Version 1");

  metadata = builder.Build(metric_ref, report, start_day_index + 1);
  ASSERT_EQ(metadata->system_profile().system_version(), "Version 23");

  metadata = builder.Build(metric_ref, report, start_day_index + 2);
  ASSERT_EQ(metadata->system_profile().system_version(), "Version 47");

  report.set_local_aggregation_period(WindowSize::WINDOW_7_DAYS);
  metadata = builder.Build(metric_ref, report, start_day_index + 6);
  ASSERT_EQ(metadata->system_profile().system_version(), "Version 1");
}

}  // namespace cobalt
