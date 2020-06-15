// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/backfill_manager.h"

#include <chrono>
#include <cstdlib>

#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt::local_aggregation {

using TimeInfo = AggregationProcedure::TimeInfo;

BackfillManager::BackfillManager(uint32_t days_to_consider)
    : backstop_days_(days_to_consider > 0 ? days_to_consider - 1 : 0) {}

util::Status BackfillManager::DoBackfill(
    AggregationProcedure::TimeInfo time_info, MetricDefinition::TimeZonePolicy time_zone,
    ReportAggregate *aggregate,
    const std::function<util::Status(AggregationProcedure::TimeInfo, ReportAggregate *)>
        &per_backfill) const {
  auto backstop_day = time_info.day_index - backstop_days_;
  if (time_info.day_index < backstop_days_) {
    backstop_day = 0;
  }
  auto backstop_hour = util::DayIndexToHourId(backstop_day);

  if (aggregate->has_hourly()) {
    auto start_hour_id = std::max(aggregate->hourly().last_hour_id() + 1, backstop_hour);
    for (auto epoch = util::DayIndexToUnixSeconds(backstop_day);
         epoch < util::DayIndexToUnixSeconds(time_info.day_index + 1);
         epoch += util::kNumUnixSecondsPerHour) {
      auto current_hour_id = util::TimeToHourId(
          std::chrono::system_clock::to_time_t(util::FromUnixSeconds(epoch)), time_zone);

      if (current_hour_id >= start_hour_id && current_hour_id <= time_info.hour_id) {
        auto status = per_backfill(TimeInfo::FromHourId(current_hour_id), aggregate);
        if (!status.ok()) {
          return status;
        }
        aggregate->mutable_hourly()->set_last_hour_id(current_hour_id);
      }
    }
  } else if (aggregate->has_daily()) {
    auto start_day_index = std::max(aggregate->daily().last_day_index() + 1, backstop_day);

    for (auto day_index = start_day_index; day_index <= time_info.day_index; day_index++) {
      auto status = per_backfill(TimeInfo::FromDayIndex(day_index), aggregate);
      if (!status.ok()) {
        return status;
      }
      aggregate->mutable_daily()->set_last_day_index(day_index);
    }
  }

  return util::Status::OK;
}

}  // namespace cobalt::local_aggregation
