// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt::local_aggregation {

// BackfillManager is a class responsible for calculating a list of TimeInfos between two provided
// TimeInfos, with a limited number of |total_backfill_window| to bound how many days/hours will be
// generated.
class BackfillManager {
 public:
  // |total_backfill_window| The maximum number of days to generate daily/hourly observations for
  // (including the day_index in |end_time_info|).
  explicit BackfillManager(uint32_t total_backfill_window);

  // CalculateBackfill generates a list of TimeInfos between |start_time| and |end_time|.
  //
  // |start_time| The oldest time to consider, if this is more than |backstop_days_| in the past,
  //              then the backstop will be used instead.
  // |end_time|   The most recent time to consider (inclusive).
  // |time_zone|  The time zone to use for calculating hour_ids.
  // |is_daily|   If true, we should generate daily TimeInfos, otherwise generate hourly.
  [[nodiscard]] std::vector<AggregationProcedure::TimeInfo> CalculateBackfill(
      AggregationProcedure::TimeInfo start_time, AggregationProcedure::TimeInfo end_time,
      MetricDefinition::TimeZonePolicy time_zone, bool is_daily) const;

 private:
  // The number of days in the past for which we should generate.
  uint32_t backstop_days_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_
