// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
namespace cobalt::local_aggregation {

class BackfillManager {
 public:
  // |backstop_days| the maximum number of days to generate daily/hourly observations for.
  explicit BackfillManager(uint32_t backstop_days);

  util::Status DoBackfill(AggregationProcedure::TimeInfo end_time_info,
                          MetricDefinition::TimeZonePolicy time_zone, ReportAggregate *aggregate,
                          const std::function<util::Status(AggregationProcedure::TimeInfo,
                                                           ReportAggregate *)> &per_backfill) const;

 private:
  uint32_t backstop_days_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_BACKFILL_MANAGER_H_
