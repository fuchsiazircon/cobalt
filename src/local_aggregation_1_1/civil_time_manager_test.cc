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
    return convert();
  }

  [[nodiscard]] std::tm utc_time(std::chrono::system_clock::time_point time) const override {
    return convert();
  }

  [[nodiscard]] std::tm local_time(std::chrono::system_clock::time_point time) const override {
    return convert();
  }

 private:
  [[nodiscard]] std::tm convert() const {
    (*count_)++;
    // Return a throwaway tm struct.
    std::time_t time = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::time_point(util::kOneDay * 10000));
    std::tm time_struct;
    gmtime_r(&time, &time_struct);
    return time_struct;
  }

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

  [[nodiscard]] const CivilTimeConverterInterface& GetConverter() const { return *converter_; }

 private:
  std::chrono::system_clock::time_point initial_time_;
  int conversion_count_;
  std::unique_ptr<MockCivilTimeConverter> converter_;
  std::unique_ptr<CivilTimeManager> civil_time_mgr_;
};

TEST_F(CivilTimeManagerTest, GetInitialUtc) {
  // The converter should be invoked once when `manager` is constructed, to get the initial time in
  // UTC. On later requests, this TimeInfo should be fetched from the cache.
  CivilTimeManager* manager = GetCivilTimeManager();
  EXPECT_EQ(GetConversionCount(), 1);

  TimeInfo initial_info = manager->GetInitialUtc();
  EXPECT_EQ(GetConversionCount(), 1);

  TimeInfo expected_info = TimeInfo::FromTimePointUtc(GetInitialTime(), GetConverter());
  EXPECT_EQ(initial_info.day_index, expected_info.day_index);
  EXPECT_EQ(initial_info.hour_id, expected_info.hour_id);
}

TEST_F(CivilTimeManagerTest, GetTimeInfoUtc) {
  CivilTimeManager* manager = GetCivilTimeManager();
  ASSERT_EQ(GetConversionCount(), 1);

  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::UTC);

  // The value of `info_0` should be fetched from the cache, and `info_1` and `info_3` need to be
  // computed.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 3);

  // Get the same TimeInfos. This time, they should all come from the cache.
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

TEST_F(CivilTimeManagerTest, GetTimeInfoLocal) {
  CivilTimeManager* manager = GetCivilTimeManager();
  ASSERT_EQ(GetConversionCount(), 1);

  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::LOCAL);

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 4);

  // Get the same TimeInfos. This time, they should come from the cache.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 4);

  EXPECT_EQ(cached_0.day_index, info_0.day_index);
  EXPECT_EQ(cached_0.hour_id, info_0.hour_id);
  EXPECT_EQ(cached_1.day_index, info_1.day_index);
  EXPECT_EQ(cached_1.hour_id, info_1.hour_id);
  EXPECT_EQ(cached_3.day_index, info_3.day_index);
  EXPECT_EQ(cached_3.hour_id, info_3.hour_id);
}

TEST_F(CivilTimeManagerTest, GetTimeInfoOtherTimeZone) {
  CivilTimeManager* manager = GetCivilTimeManager();
  ASSERT_EQ(GetConversionCount(), 1);

  MetricDefinition metric;
  metric.set_time_zone_policy(MetricDefinition::OTHER_TIME_ZONE);
  metric.set_other_time_zone("other");

  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo info_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 4);

  // Get the same TimeInfos. This time, they should come from the cache.
  // The civil time converter should not be invoked again.
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_0, manager->GetTimeInfo(0, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_1, manager->GetTimeInfo(1, metric));
  CB_ASSERT_OK_AND_ASSIGN(TimeInfo cached_3, manager->GetTimeInfo(3, metric));
  EXPECT_EQ(GetConversionCount(), 4);

  EXPECT_EQ(cached_0.day_index, info_0.day_index);
  EXPECT_EQ(cached_0.hour_id, info_0.hour_id);
  EXPECT_EQ(cached_1.day_index, info_1.day_index);
  EXPECT_EQ(cached_1.hour_id, info_1.hour_id);
  EXPECT_EQ(cached_3.day_index, info_3.day_index);
  EXPECT_EQ(cached_3.hour_id, info_3.hour_id);
}

}  // namespace
}  // namespace cobalt::local_aggregation
