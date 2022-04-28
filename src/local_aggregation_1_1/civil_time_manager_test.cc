// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/civil_time_manager.h"

#include <gtest/gtest.h>

#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/public/lib/clock_interfaces.h"
#include "src/public/lib/statusor/status_macros.h"

namespace cobalt::local_aggregation {

using util::CivilTimeConverterInterface;
using util::FakeCivilTimeConverter;
using util::TimeInfo;

class CivilTimeManagerTest : public testing::Test {
 protected:
  void SetUp() override {
    initial_time_ = std::chrono::system_clock::time_point(std::chrono::hours(10000));
    converter_ = std::make_unique<FakeCivilTimeConverter>(/*start_utc_offset=*/2,
                                                          /*start_isdst=*/false);
    civil_time_mgr_ = std::make_unique<CivilTimeManager>(initial_time_, *converter_);
  }

  [[nodiscard]] CivilTimeManager* GetCivilTimeManager() const { return civil_time_mgr_.get(); }

  [[nodiscard]] std::map<std::string, std::map<int, TimeInfo>> GetCache() const {
    return civil_time_mgr_->copy_cache();
  }

  [[nodiscard]] std::chrono::system_clock::time_point GetInitialTime() const {
    return initial_time_;
  }

  [[nodiscard]] util::CivilTimeConverterInterface* GetConverter() const { return converter_.get(); }

 private:
  std::chrono::system_clock::time_point initial_time_;
  std::unique_ptr<util::CivilTimeConverterInterface> converter_;
  std::unique_ptr<CivilTimeManager> civil_time_mgr_;
};

namespace {

TEST_F(CivilTimeManagerTest, Initialize) {
  std::map<std::string, std::map<int, TimeInfo>> cache = GetCache();
  ASSERT_EQ(cache.size(), 1);
  ASSERT_EQ(cache.count("UTC"), 1);
  ASSERT_EQ(cache["UTC"].size(), 1);
  ASSERT_EQ(cache["UTC"].count(0), 1);

  TimeInfo initial_info = cache["UTC"][0];
  TimeInfo expected_info = TimeInfo::FromTimePointUtc(GetInitialTime());
  EXPECT_EQ(initial_info.day_index, expected_info.day_index);
  EXPECT_EQ(initial_info.hour_id, expected_info.hour_id);
}

TEST_F(CivilTimeManagerTest, GetInitialUtc) {
  CivilTimeManager* manager = GetCivilTimeManager();
  TimeInfo initial_info = manager->GetInitialUtc();
  TimeInfo expected_info = TimeInfo::FromTimePointUtc(GetInitialTime());
  EXPECT_EQ(initial_info.day_index, expected_info.day_index);
  EXPECT_EQ(initial_info.hour_id, expected_info.hour_id);
}

TEST_F(CivilTimeManagerTest, GetRecordUtc) {
  CivilTimeManager* manager = GetCivilTimeManager();
  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::UTC);

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));

  std::map<std::string, std::map<int, TimeInfo>> cache = GetCache();
  ASSERT_EQ(cache.size(), 1);
  ASSERT_EQ(cache.count("UTC"), 1);
  ASSERT_EQ(cache["UTC"].size(), 3);
  ASSERT_EQ(cache["UTC"].count(0), 1);
  ASSERT_EQ(cache["UTC"].count(1), 1);
  ASSERT_EQ(cache["UTC"].count(3), 1);

  std::chrono::system_clock::time_point initial = GetInitialTime();
  TimeInfo expected_0 = TimeInfo::FromTimePointUtc(initial);
  TimeInfo expected_1 = TimeInfo::FromTimePointUtc(initial - util::kOneHour);
  TimeInfo expected_3 = TimeInfo::FromTimePointUtc(initial - util::kOneHour * 3);

  EXPECT_EQ(info_0.day_index, expected_0.day_index);
  EXPECT_EQ(info_0.hour_id, expected_0.hour_id);
  EXPECT_EQ(info_1.day_index, expected_1.day_index);
  EXPECT_EQ(info_1.hour_id, expected_1.hour_id);
  EXPECT_EQ(info_3.day_index, expected_3.day_index);
  EXPECT_EQ(info_3.hour_id, expected_3.hour_id);

  // Get the same TimeInfos. This time, they should come from the cache.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));

  EXPECT_EQ(cached_0.day_index, expected_0.day_index);
  EXPECT_EQ(cached_0.hour_id, expected_0.hour_id);
  EXPECT_EQ(cached_1.day_index, expected_1.day_index);
  EXPECT_EQ(cached_1.hour_id, expected_1.hour_id);
  EXPECT_EQ(cached_3.day_index, expected_3.day_index);
  EXPECT_EQ(cached_3.hour_id, expected_3.hour_id);
}

TEST_F(CivilTimeManagerTest, AddRecordMultiKey) {
  CivilTimeManager* manager = GetCivilTimeManager();

  MetricDefinition local_metric;
  local_metric.set_time_zone_policy(MetricDefinition::LOCAL);

  MetricDefinition other_tz_metric;
  other_tz_metric.set_time_zone_policy(MetricDefinition::OTHER_TIME_ZONE);
  other_tz_metric.set_other_time_zone("other");

  ASSERT_TRUE(manager->GetTimeInfo(0, local_metric).ok());
  ASSERT_TRUE(manager->GetTimeInfo(1, local_metric).ok());

  ASSERT_TRUE(manager->GetTimeInfo(0, other_tz_metric).ok());
  ASSERT_TRUE(manager->GetTimeInfo(1, other_tz_metric).ok());

  std::map<std::string, std::map<int, TimeInfo>> cache = GetCache();
  ASSERT_EQ(cache.size(), 3);
  ASSERT_EQ(cache.count("UTC"), 1);
  ASSERT_EQ(cache.count("LOCAL"), 1);
  ASSERT_EQ(cache.count("other"), 1);

  ASSERT_EQ(cache["UTC"].size(), 1);
  ASSERT_EQ(cache["LOCAL"].size(), 2);
  ASSERT_EQ(cache["other"].size(), 2);

  EXPECT_EQ(cache["UTC"].count(0), 1);
  EXPECT_EQ(cache["LOCAL"].count(0), 1);
  EXPECT_EQ(cache["LOCAL"].count(1), 1);
  EXPECT_EQ(cache["other"].count(0), 1);
  EXPECT_EQ(cache["other"].count(1), 1);
}

TEST_F(CivilTimeManagerTest, GetRecordOtherTimeZone) {
  CivilTimeManager* manager = GetCivilTimeManager();

  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::OTHER_TIME_ZONE);
  metric.set_other_time_zone("other");

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));

  std::map<std::string, std::map<int, TimeInfo>> cache = GetCache();

  std::chrono::system_clock::time_point initial = GetInitialTime();
  CivilTimeConverterInterface* converter = GetConverter();
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo expected_0,
                          TimeInfo::FromTimePoint(initial, *converter, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo expected_1,
                          TimeInfo::FromTimePoint(initial - util::kOneHour, *converter, metric));

  EXPECT_EQ(info_0.day_index, expected_0.day_index);
  EXPECT_EQ(info_0.hour_id, expected_0.hour_id);
  EXPECT_EQ(info_1.day_index, expected_1.day_index);
  EXPECT_EQ(info_1.hour_id, expected_1.hour_id);

  // Get the same TimeInfos. This time, they should come from the cache.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));

  EXPECT_EQ(cached_0.day_index, expected_0.day_index);
  EXPECT_EQ(cached_0.hour_id, expected_0.hour_id);
  EXPECT_EQ(cached_1.day_index, expected_1.day_index);
  EXPECT_EQ(cached_1.hour_id, expected_1.hour_id);
}

}  // namespace

}  // namespace cobalt::local_aggregation
