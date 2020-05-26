// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/count_aggregation_procedure.h"

#include <tuple>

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

std::optional<lib::statusor::StatusOr<std::unique_ptr<Observation2>>>
CountAggregationProcedure::MaybeGenerateObservation(const TimeInfo & /* time_info */,
                                                    const logger::Encoder *encoder,
                                                    ReportAggregate *aggregate) {
  std::vector<std::tuple<std::vector<uint32_t>, int64_t>> data;
  data.reserve(aggregate->by_event_code_size());

  for (auto &event_code : *aggregate->mutable_by_event_code()) {
    data.emplace_back(std::make_tuple(config::UnpackEventCodes(event_code.first),
                                      event_code.second.current_hour().count()));
  }

  aggregate->clear_by_event_code();

  return encoder->EncodeIntegerObservation(data);
}

}  // namespace cobalt::local_aggregation
