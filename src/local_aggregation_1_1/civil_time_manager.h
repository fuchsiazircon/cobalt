// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_CIVIL_TIME_MANAGER_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_CIVIL_TIME_MANAGER_H_

#include "src/lib/util/datetime_util.h"
#include "src/public/lib/clock_interfaces.h"
#include "src/public/lib/statusor/status_macros.h"
#include "src/public/lib/statusor/statusor.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt::local_aggregation {

class CivilTimeManager {
 public:
  CivilTimeManager(std::chrono::system_clock::time_point initial_time,
                   const util::CivilTimeConverterInterface& civil_time_converter)
      : initial_time_(initial_time), civil_time_converter_(civil_time_converter) {
    util::TimeInfo initial_utc = util::TimeInfo::FromTimePointUtc(initial_time);
    AddDailyRecord("UTC", 0, initial_utc);
    AddHourlyRecord("UTC", 0, initial_utc);
  }

  struct TimeInfoRecord {
    // The entry at index `i` is the TimeInfo corresponding to the day index of `system_time_` minus
    // `i` days.
    std::map<int, util::TimeInfo> daily;
    // The entry at index `i` is the TimeInfo corresponding to the hour ID fo `system_time_` minus
    // `i` hours.
    std::map<int, util::TimeInfo> hourly;
  };

  util::TimeInfo GetInitialUtc() { return cache_["UTC"].daily[0]; }

  lib::statusor::StatusOr<util::TimeInfo> GetDailyTimeInfo(int past_days,
                                                           const MetricDefinition& metric) {
    std::string time_zone_id = GetTimeZoneId(metric);
    if (cache_[time_zone_id].daily.count(past_days) == 0) {
      CB_ASSIGN_OR_RETURN(util::TimeInfo time_info,
                          util::TimeInfo::FromTimePoint(initial_time_ - util::kOneDay * past_days,
                                                        civil_time_converter_, metric));
      AddDailyRecord(time_zone_id, past_days, time_info);
      return time_info;
    }
    return cache_[time_zone_id].daily[past_days];
  }

  lib::statusor::StatusOr<util::TimeInfo> GetHourlyTimeInfo(int past_hours,
                                                            const MetricDefinition& metric) {
    std::string time_zone_id = GetTimeZoneId(metric);
    if (cache_[time_zone_id].hourly.count(past_hours) == 0) {
      CB_ASSIGN_OR_RETURN(util::TimeInfo time_info,
                          util::TimeInfo::FromTimePoint(initial_time_ - util::kOneHour * past_hours,
                                                        civil_time_converter_, metric));
      AddHourlyRecord(time_zone_id, past_hours, time_info);
      return time_info;
    }
    return cache_[time_zone_id].hourly[past_hours];
  }

 private:
  void AddDailyRecord(const std::string& time_zone_id, int past_days, util::TimeInfo time_info) {
    cache_[time_zone_id].daily.try_emplace(past_days, time_info);
  }

  void AddHourlyRecord(const std::string& time_zone_id, int past_hours, util::TimeInfo time_info) {
    cache_[time_zone_id].hourly.try_emplace(past_hours, time_info);
  }

  std::string GetTimeZoneId(const MetricDefinition& metric) {
    switch (metric.time_zone_policy()) {
      case MetricDefinition::UTC:
        return "UTC";
      case MetricDefinition::LOCAL:
        return "LOCAL";
      case MetricDefinition::OTHER_TIME_ZONE:
        return metric.other_time_zone();
      default:
        return "";
    }
  }

  std::chrono::system_clock::time_point initial_time_;
  const util::CivilTimeConverterInterface& civil_time_converter_;
  std::map<std::string, TimeInfoRecord> cache_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_CIVIL_TIME_MANAGER_H_
