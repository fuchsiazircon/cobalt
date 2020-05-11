// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/count_aggregation_procedure.h"

#include "src/registry/packed_event_codes.h"

namespace cobalt::local_aggregation {

void CountAggregationProcedure::UpdateAggregate(const logger::EventRecord &event_record,
                                                ReportAggregate *aggregate) {
  auto *data =
      (*aggregate
            ->mutable_by_event_code())[config::PackEventCodes(
                                           event_record.event()->occurrence_event().event_code())]
          .mutable_current_hour();

  data->set_count(data->count() + 1);
}

std::vector<logger::Encoder::SimpleResult> CountAggregationProcedure::MaybeGenerateObservations(
    const TimeInfo & /* time_info */, const logger::Encoder *encoder, ReportAggregate *aggregate) {
  std::vector<logger::Encoder::SimpleResult> results;
  for (auto &event_code : *aggregate->mutable_by_event_code()) {
    results.push_back(encoder->EncodeIntegerObservation(config::UnpackEventCodes(event_code.first),
                                                        event_code.second.current_hour().count()));
  }

  aggregate->clear_by_event_code();

  return results;
}

}  // namespace cobalt::local_aggregation
