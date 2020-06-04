// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_AGGREGATION_PROCEDURES_HOURLY_AGGREGATION_PROCEDURE_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_AGGREGATION_PROCEDURES_HOURLY_AGGREGATION_PROCEDURE_H_

#include "src/lib/statusor/statusor.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"

namespace cobalt::local_aggregation {

class HourlyAggregationProcedure : public AggregationProcedure {
 public:
  void UpdateAggregate(const logger::EventRecord &event_record, ReportAggregate *aggregate) final;
  lib::statusor::StatusOr<GeneratedObservations> GenerateObservations(
      const TimeInfo &time_info, const logger::Encoder *encoder, ReportAggregate *aggregate) final;

 protected:
  virtual void UpdateHourlyAggregate(const logger::EventRecord &event_record,
                                     EventCodeAggregate *aggregate) = 0;

  virtual lib::statusor::StatusOr<std::unique_ptr<Observation2>> GenerateHourlyObservation(
      const logger::Encoder *encoder, EventCodeAggregate *aggregate) = 0;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_AGGREGATION_PROCEDURES_HOURLY_AGGREGATION_PROCEDURE_H_
