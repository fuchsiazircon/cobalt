// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/civil_time_manager.h"

#include <gtest/gtest.h>

#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/public/lib/clock_interfaces.h"
#include "src/public/lib/statusor/status_macros.h"
#include "src/public/lib/statusor/statusor.h"

namespace cobalt::local_aggregation {
namespace {

using lib::statusor::StatusOr;
using util::CivilTimeConverterInterface;
using util::TimeInfo;

class MockCivilTimeConverter : public CivilTimeConverterInterface {
 public:
  void SetConversionCount(int* count) { count_ = count; }

  [[nodiscard]] StatusOr<std::tm> civil_time(std::chrono::system_clock::time_point time,
                                             const std::string& time_zone) const override {
    (*count_)++;
    // Return a throwaway tm struct.
    std::time_t time_t = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::time_point(util::kOneDay * 10000));
    std::tm time_struct;
    gmtime_r(&time_t, &time_struct);
    return time_struct;
  }

 private:
  int* count_;
};

class CivilTimeManagerTest : public testing::Test {
 protected:
  void SetUp() override {
    initial_time_ = std::chrono::system_clock::time_point(std::chrono::hours(10000));
    conversion_count_ = 0;
    converter_ = std::make_unique<MockCivilTimeConverter>();
    converter_->SetConversionCount(&conversion_count_);
    civil_time_mgr_ = std::make_unique<CivilTimeManager>(initial_time_, *converter_);
  }

  [[nodiscard]] CivilTimeManager* GetCivilTimeManager() const { return civil_time_mgr_.get(); }

  [[nodiscard]] std::chrono::system_clock::time_point GetInitialTime() const {
    return initial_time_;
  }

  [[nodiscard]] int GetConversionCount() const { return conversion_count_; }

 private:
  std::chrono::system_clock::time_point initial_time_;
  int conversion_count_;
  std::unique_ptr<MockCivilTimeConverter> converter_;
  std::unique_ptr<CivilTimeManager> civil_time_mgr_;
};

TEST_F(CivilTimeManagerTest, GetInitialUtc) {
  CivilTimeManager* manager = GetCivilTimeManager();
  TimeInfo initial_info = manager->GetInitialUtc();
  TimeInfo expected_info = TimeInfo::FromTimePointUtc(GetInitialTime());
  EXPECT_EQ(initial_info.day_index, expected_info.day_index);
  EXPECT_EQ(initial_info.hour_id, expected_info.hour_id);
  EXPECT_EQ(GetConversionCount(), 0);
}

TEST_F(CivilTimeManagerTest, GetTimeInfoUtc) {
  CivilTimeManager* manager = GetCivilTimeManager();
  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::UTC);

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 0);

  // Get the same TimeInfos. This time, they should come from the cache.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 0);

  EXPECT_EQ(cached_0.day_index, info_0.day_index);
  EXPECT_EQ(cached_0.hour_id, info_0.hour_id);
  EXPECT_EQ(cached_1.day_index, info_1.day_index);
  EXPECT_EQ(cached_1.hour_id, info_1.hour_id);
  EXPECT_EQ(cached_3.day_index, info_3.day_index);
  EXPECT_EQ(cached_3.hour_id, info_3.hour_id);
}

TEST_F(CivilTimeManagerTest, GetTimeInfoLocal) {
  CivilTimeManager* manager = GetCivilTimeManager();
  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::LOCAL);

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 0);

  // Get the same TimeInfos. This time, they should come from the cache.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 0);

  EXPECT_EQ(cached_0.day_index, info_0.day_index);
  EXPECT_EQ(cached_0.hour_id, info_0.hour_id);
  EXPECT_EQ(cached_1.day_index, info_1.day_index);
  EXPECT_EQ(cached_1.hour_id, info_1.hour_id);
  EXPECT_EQ(cached_3.day_index, info_3.day_index);
  EXPECT_EQ(cached_3.hour_id, info_3.hour_id);
}

TEST_F(CivilTimeManagerTest, GetTimeInfoOtherTimeZone) {
  CivilTimeManager* manager = GetCivilTimeManager();
  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::OTHER_TIME_ZONE);
  metric.set_other_time_zone("other");

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 3);

  // Get the same TimeInfos. This time, they should come from the cache.
  // The civil time converter should not be invoked again.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 3);

  EXPECT_EQ(cached_0.day_index, info_0.day_index);
  EXPECT_EQ(cached_0.hour_id, info_0.hour_id);
  EXPECT_EQ(cached_1.day_index, info_1.day_index);
  EXPECT_EQ(cached_1.hour_id, info_1.hour_id);
  EXPECT_EQ(cached_3.day_index, info_3.day_index);
  EXPECT_EQ(cached_3.hour_id, info_3.hour_id);
}

}  // namespace
}  // namespace cobalt::local_aggregation
