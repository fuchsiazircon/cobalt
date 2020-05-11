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

std::vector<logger::Encoder::Result> CountAggregationProcedure::MaybeGenerateObservations(
    logger::MetricRef metric_ref, const ReportDefinition *report, const TimeInfo &time_info,
    const logger::Encoder *encoder, ReportAggregate *aggregate) {
  std::vector<logger::Encoder::Result> results;
  for (auto event_code = aggregate->mutable_by_event_code()->begin();
       event_code != aggregate->mutable_by_event_code()->end(); event_code++) {
    auto *data = event_code->second.mutable_current_hour();
    auto count = data->count();
    data->set_count(0);

    results.push_back(
        encoder->EncodeIntegerObservation(metric_ref, report, time_info.final_day_index_local,
                                          config::UnpackEventCodes(event_code->first), count));
  }

  return results;
}

}  // namespace cobalt::local_aggregation
