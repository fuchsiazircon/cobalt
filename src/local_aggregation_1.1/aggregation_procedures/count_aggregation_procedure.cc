// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/count_aggregation_procedure.h"

#include <tuple>

#include "src/lib/statusor/status_macros.h"
#include "src/lib/util/datetime_util.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/pb/observation.pb.h"
#include "src/registry/packed_event_codes.h"

namespace cobalt::local_aggregation {

void CountAggregationProcedure::UpdateEventCodeAggregate(const logger::EventRecord &event_record,
                                                         EventCodeAggregate *aggregate) {
  auto &data = (*aggregate->mutable_by_event_code())[config::PackEventCodes(
      event_record.event()->occurrence_event().event_code())];

  data.set_count(data.count() + 1);
}

lib::statusor::StatusOr<std::unique_ptr<Observation>>
CountAggregationProcedure::GenerateHourlyObservation(const logger::Encoder *encoder,
                                                     EventCodeAggregate *aggregate,
                                                     const std::set<uint32_t> &event_vectors) {
  std::vector<std::tuple<std::vector<uint32_t>, int64_t>> data;
  data.reserve(event_vectors.size());

  for (const auto &event_vector : event_vectors) {
    if (const auto &it = aggregate->by_event_code().find(event_vector);
        it != aggregate->by_event_code().end()) {
      data.emplace_back(
          std::make_tuple(config::UnpackEventCodes(event_vector), it->second.count()));
    }
  }

  return encoder->EncodeIntegerObservation(data);
}

std::string CountAggregationProcedure::DebugString() const { return "COUNT"; }

}  // namespace cobalt::local_aggregation
