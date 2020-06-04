// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/hourly_aggregation_procedure.h"

#include <tuple>

#include "src/lib/statusor/status_macros.h"
#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/pb/observation2.pb.h"
#include "src/registry/packed_event_codes.h"

namespace cobalt::local_aggregation {

void HourlyAggregationProcedure::UpdateAggregate(const logger::EventRecord &event_record,
                                                 ReportAggregate *aggregate) {
  auto &hourly_data =
      (*aggregate->mutable_hourly()->mutable_by_hour_id())[event_record.event()->hour_id()];

  UpdateHourlyAggregate(event_record, &hourly_data);
}

lib::statusor::StatusOr<AggregationProcedure::GeneratedObservations>
HourlyAggregationProcedure::GenerateObservations(const TimeInfo &time_info,
                                                 const logger::Encoder *encoder,
                                                 ReportAggregate *aggregate) {
  GeneratedObservations results;
  std::vector<uint32_t> generated_hours;

  for (auto &hour : *aggregate->mutable_hourly()->mutable_by_hour_id()) {
    if (hour.first <= time_info.hour_id) {
      generated_hours.push_back(hour.first);

      CB_ASSIGN_OR_RETURN(auto observation, GenerateHourlyObservation(encoder, &hour.second));

      results[util::HourIdToDayIndex(hour.first)].push_back(std::move(observation));
    }
  }

  for (const auto hour : generated_hours) {
    aggregate->mutable_hourly()->mutable_by_hour_id()->erase(hour);
  }

  return results;
}

}  // namespace cobalt::local_aggregation
