// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "analyzer/store/observation_store.h"

#include <memory>
#include <string>
#include <vector>

#include "analyzer/store/store.h"

#include "./observation.pb.h"

namespace cobalt {
namespace analyzer {

namespace {
std::string MetadataToRowKey(const ObservationMetadata& metadata) {
  std::string out(128, 0);
  // TODO(rudominer) Set these value.
  int64_t current_time = 0;
  int64_t random = 0;

  // TODO(bittau): the key should be binary (e.g., a big-endian encoding of the
  // struct representing the key).  Right now it's human readable for easy
  // debugging.
  snprintf(&out[0], sizeof(out), "%.10u:%.10u:%.10u:%.10u:%.20lu:%.20lu",
           metadata.customer_id(), metadata.project_id(), metadata.metric_id(),
           metadata.day_index(), current_time, random);

  return out;
}
}  // namespace

// Constructs an ObservationStore that wraps an underlying data store.
ObservationStore::ObservationStore(std::shared_ptr<Store> store)
    : store_(store) {}

// Adds an Observation and its metadata to the store.
Status ObservationStore::AddObservation(const ObservationMetadata& metadata,
                                        const Observation& observation) {
  std::string row_key = MetadataToRowKey(metadata);
  std::vector<std::string> part_names;
  std::vector<std::string> serialized_observation_parts;
  for (const auto& pair : observation.parts()) {
    part_names.emplace_back(pair.first);
    serialized_observation_parts.emplace_back();
    pair.second.SerializeToString(&serialized_observation_parts.back());
  }
  return store_->WriteRow(Store::kObservations, std::move(row_key),
                          std::move(part_names),
                          std::move(serialized_observation_parts));
}

ObservationStore::QueryResponse ObservationStore::QueryObservations(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    std::vector<std::string> parts, uint32_t start_day_index,
    uint32_t end_day_index, size_t max_results, std::string pagination_token) {
  return QueryResponse();
}

}  // namespace analyzer
}  // namespace cobalt
