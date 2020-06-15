// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/backfill_manager.h"

#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

namespace cobalt::local_aggregation {

util::Status BackfillManager::DoBackfill(
    AggregationProcedure::TimeInfo end_time_info, bool is_daily,
    const std::function<util::Status(AggregationProcedure::TimeInfo time_info)> &per_backfill) {
  per_backfill(end_time_info);

  return util::Status::OK;
}

}  // namespace cobalt::local_aggregation
