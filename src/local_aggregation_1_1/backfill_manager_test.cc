// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/backfill_manager.h"

#include <memory>

#include <gtest/gtest.h>

#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h"

namespace cobalt::local_aggregation {

using TimeInfo = util::TimeInfo;

namespace {
MetricDefinition MetricWithTimeZonePolicy(MetricDefinition::TimeZonePolicy policy) {
  MetricDefinition metric;
  metric.set_time_zone_policy(policy);
  return metric;
}

std::vector<uint32_t> ToHourIds(std::vector<TimeInfo> times) {
  std::vector<uint32_t> output;
  std::transform(times.begin(), times.end(), std::back_inserter(output),
                 [](TimeInfo time) { return time.hour_id; });
  return output;
}

std::vector<uint32_t> ToDayIndices(std::vector<TimeInfo> times) {
  std::vector<uint32_t> output;
  std::transform(times.begin(), times.end(), std::back_inserter(output),
                 [](TimeInfo time) { return time.day_index; });
  return output;
}
}  // namespace

TEST(BackfillManager, HourlyBackfill) {
  BackfillManager manager(2);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  const uint32_t kStartHourId = 10001;
  const uint32_t kNumHoursToGenerate = 5;

  std::vector<uint32_t> hour_sequence = ToHourIds(manager.CalculateBackfill(
      TimeInfo::FromHourId(kStartHourId),
      TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::UTC), false));

  ASSERT_EQ(hour_sequence, std::vector<uint32_t>({10003, 10005, 10007, 10009, 10011}));
}

TEST(BackfillManager, HourlyBackfillEdgecase) {
  BackfillManager manager(2);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  // This edgecase was discovered in testing.
  // When end_epoch is set to end.day_index + 1, this will fail.
  // When end_epoch is set to end.day_index + 2, this passes.
  auto start = TimeInfo::FromHourId(0);
  auto end = TimeInfo{18675, 896489};

  std::vector<uint32_t> hour_sequence = ToHourIds(manager.CalculateBackfill(
      start, end, converter.get(), MetricWithTimeZonePolicy(MetricDefinition::UTC), false));

  ASSERT_EQ(hour_sequence[hour_sequence.size() - 1], 896489);
}

TEST(BackfillManager, HourlyBackstopDayAligned) {
  BackfillManager manager(1);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  const uint32_t kStartDayIndex = 100;
  const uint32_t kStartHourId = (kStartDayIndex * util::kHourIdsPerDay) + 1;
  // Last hour ID of the day
  const uint32_t kEndHourId = kStartHourId + (util::kHourIdsPerDay * 2) - 2;

  std::vector<uint32_t> hour_sequence = ToHourIds(manager.CalculateBackfill(
      TimeInfo::FromHourId(kStartHourId), TimeInfo::FromHourId(kEndHourId), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::UTC), false));

  ASSERT_EQ(hour_sequence.size(), 24);
  ASSERT_EQ(*hour_sequence.rbegin(), kEndHourId);
}

TEST(BackfillManager, HourlyBackstopDayUnaligned) {
  BackfillManager manager(1);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  const uint32_t kStartDayIndex = 100;
  const uint32_t kStartHourId = (kStartDayIndex * util::kHourIdsPerDay) + 1;
  // 4 Hours before the end of the day
  const uint32_t kEndHourId = kStartHourId + (util::kHourIdsPerDay * 2) - 10;

  std::vector<uint32_t> hour_sequence = ToHourIds(manager.CalculateBackfill(
      TimeInfo::FromHourId(kStartHourId), TimeInfo::FromHourId(kEndHourId), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::UTC), false));

  ASSERT_EQ(*hour_sequence.rbegin(), kEndHourId);
  ASSERT_EQ(hour_sequence.size(), 20);
}

TEST(BackfillManager, DailyBackfill) {
  BackfillManager manager(5);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  const uint32_t kStartDayIndex = 10001;
  const uint32_t kNumDaysToGenerate = 5;

  std::vector<uint32_t> day_sequence = ToDayIndices(manager.CalculateBackfill(
      TimeInfo::FromDayIndex(kStartDayIndex),
      TimeInfo::FromDayIndex(kStartDayIndex + kNumDaysToGenerate), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::UTC), true));

  ASSERT_EQ(day_sequence, std::vector<uint32_t>({10002, 10003, 10004, 10005, 10006}));
}

TEST(BackfillManager, DailyBackstop) {
  BackfillManager manager(10);
  std::unique_ptr<util::UtcTimeConverter> converter = std::make_unique<util::UtcTimeConverter>();

  const uint32_t kStartDayIndex = 100;
  const uint32_t kEndDayIndex = 120;

  std::vector<uint32_t> day_sequence = ToDayIndices(manager.CalculateBackfill(
      TimeInfo::FromDayIndex(kStartDayIndex), TimeInfo::FromDayIndex(kEndDayIndex), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::UTC), true));

  ASSERT_EQ(day_sequence.size(), 10);
  ASSERT_EQ(*day_sequence.rbegin(), kEndDayIndex);
}

// When the time zone isn't observing DST, the set of hour IDs returned by the backfill manager
// for an hourly OTHER_TIME_ZONE metric should be the same as the set of hour IDs for a UTC metric.
//
// When the time zone is observing DST, the set of hour IDs returned by the backfill manager
// for an hourly OTHER_TIME_ZONE metric should be shifted by 1 from the set of hour IDs for a UTC
// metric.
//
// (The start and end hour IDs are assumed to have been computed with respect to the correct
// time zone; this is the ObservationGenerator's responsibility.)
TEST(BackfillManager, HourlyBackfillOtherTimeZone) {
  BackfillManager manager(2);
  std::unique_ptr<util::TestLocalTimeConverter> converter =
      std::make_unique<util::TestLocalTimeConverter>(/*utc_offset=*/-2, /*is_dst=*/false);

  const uint32_t kStartHourId = 10001;
  const uint32_t kNumHoursToGenerate = 5;

  std::vector<uint32_t> no_dst_hour_sequence = ToHourIds(manager.CalculateBackfill(
      TimeInfo::FromHourId(kStartHourId),
      TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::OTHER_TIME_ZONE), false));

  EXPECT_EQ(no_dst_hour_sequence, std::vector<uint32_t>({10003, 10005, 10007, 10009, 10011}));

  converter.reset(new util::TestLocalTimeConverter(/*utc_offset=*/-2, /*is_dst=*/true));

  std::vector<uint32_t> dst_hour_sequence = ToHourIds(manager.CalculateBackfill(
      TimeInfo::FromHourId(kStartHourId),
      TimeInfo::FromHourId(kStartHourId + (kNumHoursToGenerate * 2)), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::OTHER_TIME_ZONE), false));

  EXPECT_EQ(dst_hour_sequence, std::vector<uint32_t>({10002, 10004, 10006, 10008, 10010}));
}

// The set of day indices returned for a daily OTHER_TIME_ZONE metric should be the same as those
// returned for a UTC metric, regardless of DST.
TEST(BackfillManager, DailyBackfillOtherTimeZone) {
  BackfillManager manager(5);
  std::unique_ptr<util::TestLocalTimeConverter> converter =
      std::make_unique<util::TestLocalTimeConverter>(/*utc_offset=*/-2, /*is_dst*/ false);

  const uint32_t kStartDayIndex = 10001;
  const uint32_t kNumDaysToGenerate = 5;

  std::vector<uint32_t> no_dst_day_sequence = ToDayIndices(manager.CalculateBackfill(
      TimeInfo::FromDayIndex(kStartDayIndex),
      TimeInfo::FromDayIndex(kStartDayIndex + kNumDaysToGenerate), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::OTHER_TIME_ZONE), true));

  std::vector<uint32_t> expected = {10002, 10003, 10004, 10005, 10006};
  EXPECT_EQ(no_dst_day_sequence, expected);

  converter.reset(new util::TestLocalTimeConverter(/*utc_offset=*/-2, /*is_dst=*/true));

  std::vector<uint32_t> dst_day_sequence = ToDayIndices(manager.CalculateBackfill(
      TimeInfo::FromDayIndex(kStartDayIndex),
      TimeInfo::FromDayIndex(kStartDayIndex + kNumDaysToGenerate), converter.get(),
      MetricWithTimeZonePolicy(MetricDefinition::OTHER_TIME_ZONE), true));

  EXPECT_EQ(dst_day_sequence, expected);
}

}  // namespace cobalt::local_aggregation
