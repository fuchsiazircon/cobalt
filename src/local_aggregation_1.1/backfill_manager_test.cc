// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/backfill_manager.h"

#include "src/lib/util/datetime_util.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

TEST(BackfillManager, HourlyBackfill) {
  BackfillManager manager(2);

  const uint32_t kStartHourId = 10001;
  const uint32_t kNumHoursToGenerate = 50;

  ReportAggregate aggregate;
  aggregate.mutable_hourly()->set_last_hour_id(kStartHourId);

  uint32_t next_expected_hour_id = kStartHourId + 2;
  manager.DoBackfill(
      AggregationProcedure::TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)),
      MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [next_expected_hour_id](AggregationProcedure::TimeInfo time_info,
                              ReportAggregate* /* report_aggregate */) mutable {
        EXPECT_EQ(time_info.hour_id, next_expected_hour_id);
        next_expected_hour_id += 2;

        return util::Status::OK;
      });

  ASSERT_EQ(aggregate.hourly().last_hour_id(), kStartHourId + (kNumHoursToGenerate * 2));
}

TEST(BackfillManager, HourlyBackstop) {
  BackfillManager manager(2);
  const uint32_t kStartHourId = 10001;
  const uint32_t kNumHoursToGenerate = 24 * 3;

  ReportAggregate aggregate;
  aggregate.mutable_hourly()->set_last_hour_id(kStartHourId);

  uint32_t next_expected_hour_id =
      util::DayIndexToHourId(util::HourIdToDayIndex(kStartHourId) + 1) + 1;
  manager.DoBackfill(
      AggregationProcedure::TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)),
      MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [next_expected_hour_id](AggregationProcedure::TimeInfo time_info,
                              ReportAggregate* /* report_aggregate */) mutable {
        EXPECT_EQ(time_info.hour_id, next_expected_hour_id);
        next_expected_hour_id += 2;

        return util::Status::OK;
      });

  ASSERT_EQ(aggregate.hourly().last_hour_id(), kStartHourId + (kNumHoursToGenerate * 2));
}

}  // namespace cobalt::local_aggregation
