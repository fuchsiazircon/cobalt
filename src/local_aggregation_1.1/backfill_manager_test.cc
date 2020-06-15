// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/backfill_manager.h"

#include "src/lib/util/datetime_util.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::local_aggregation {

using TimeInfo = AggregationProcedure::TimeInfo;

TEST(BackfillManager, HourlyBackfill) {
  BackfillManager manager(2);

  const uint32_t kStartHourId = 10001;
  const uint32_t kNumHoursToGenerate = 5;

  ReportAggregate aggregate;
  aggregate.mutable_hourly()->set_last_hour_id(kStartHourId);

  std::vector<uint32_t> hour_sequence;
  manager.DoBackfill(
      TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)),
      MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [&hour_sequence](TimeInfo time_info, ReportAggregate* /* report_aggregate */) mutable {
        hour_sequence.push_back(time_info.hour_id);

        return util::Status::OK;
      });

  ASSERT_EQ(hour_sequence, std::vector<uint32_t>({10003, 10005, 10007, 10009, 10011}));
  ASSERT_EQ(aggregate.hourly().last_hour_id(), kStartHourId + (kNumHoursToGenerate * 2));
}

TEST(BackfillManager, HourlyBackstopDayAligned) {
  BackfillManager manager(1);
  const uint32_t kStartDayIndex = 100;
  const uint32_t kStartHourId = (kStartDayIndex * util::kHourIdsPerDay) + 1;
  // Last hour ID of the day
  const uint32_t kEndHourId = kStartHourId + (util::kHourIdsPerDay * 2) - 2;

  ReportAggregate aggregate;
  aggregate.mutable_hourly()->set_last_hour_id(kStartHourId);

  std::vector<uint32_t> hour_sequence;
  manager.DoBackfill(
      TimeInfo::FromHourId(kEndHourId), MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [&hour_sequence](TimeInfo time_info, ReportAggregate* /* report_aggregate */) mutable {
        hour_sequence.push_back(time_info.hour_id);

        return util::Status::OK;
      });

  ASSERT_EQ(hour_sequence.size(), 24);
  ASSERT_EQ(*hour_sequence.rbegin(), kEndHourId);
  ASSERT_EQ(aggregate.hourly().last_hour_id(), kEndHourId);
}

TEST(BackfillManager, HourlyBackstopDayUnaligned) {
  BackfillManager manager(1);
  const uint32_t kStartDayIndex = 100;
  const uint32_t kStartHourId = (kStartDayIndex * util::kHourIdsPerDay) + 1;
  // 4 Hours before the end of the day
  const uint32_t kEndHourId = kStartHourId + (util::kHourIdsPerDay * 2) - 10;

  ReportAggregate aggregate;
  aggregate.mutable_hourly()->set_last_hour_id(kStartHourId);

  std::vector<uint32_t> hour_sequence;
  manager.DoBackfill(
      TimeInfo::FromHourId(kEndHourId), MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [&hour_sequence](TimeInfo time_info, ReportAggregate* /* report_aggregate */) mutable {
        hour_sequence.push_back(time_info.hour_id);

        return util::Status::OK;
      });

  ASSERT_EQ(*hour_sequence.rbegin(), kEndHourId);
  ASSERT_EQ(hour_sequence.size(), 20);
  ASSERT_EQ(aggregate.hourly().last_hour_id(), kEndHourId);
}

TEST(BackfillManager, DailyBackfill) {
  BackfillManager manager(5);

  const uint32_t kStartDayIndex = 10001;
  const uint32_t kNumDaysToGenerate = 5;

  ReportAggregate aggregate;
  aggregate.mutable_daily()->set_last_day_index(kStartDayIndex);

  std::vector<uint32_t> day_sequence;
  manager.DoBackfill(
      TimeInfo::FromDayIndex(kStartDayIndex + kNumDaysToGenerate),
      MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [&day_sequence](TimeInfo time_info, ReportAggregate* /* report_aggregate */) mutable {
        day_sequence.push_back(time_info.day_index);

        return util::Status::OK;
      });

  ASSERT_EQ(day_sequence, std::vector<uint32_t>({10002, 10003, 10004, 10005, 10006}));
  ASSERT_EQ(aggregate.daily().last_day_index(), kStartDayIndex + kNumDaysToGenerate);
}

TEST(BackfillManager, DailyBackstop) {
  BackfillManager manager(10);
  const uint32_t kStartDayIndex = 100;
  const uint32_t kEndDayIndex = 120;

  ReportAggregate aggregate;
  aggregate.mutable_daily()->set_last_day_index(kStartDayIndex);

  std::vector<uint32_t> day_sequence;
  manager.DoBackfill(
      TimeInfo::FromDayIndex(kEndDayIndex), MetricDefinition_TimeZonePolicy_UTC, &aggregate,
      [&day_sequence](TimeInfo time_info, ReportAggregate* /* report_aggregate */) mutable {
        day_sequence.push_back(time_info.day_index);

        return util::Status::OK;
      });

  ASSERT_EQ(day_sequence.size(), 10);
  ASSERT_EQ(*day_sequence.rbegin(), kEndDayIndex);
  ASSERT_EQ(aggregate.daily().last_day_index(), kEndDayIndex);
}

}  // namespace cobalt::local_aggregation
