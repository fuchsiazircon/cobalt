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

// Constructs an ObservationStore that wraps an underlying data store.
ObservationStore::ObservationStore(std::shared_ptr<Store> store)
    : store_(store) {}

// Adds an Observation and its metadata to the store.
ObservationStore::Status ObservationStore::AddObservation(
    const ObservationMetadata& metadata, const Observation& observation) {
  return kOK;
}

ObservationStore::QueryResponse ObservationStore::QueryObservations(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    std::vector<std::string> parts, uint32_t start_day_index,
    uint32_t end_day_index, size_t max_results, std::string pagination_token) {
  return QueryResponse();
}

}  // namespace analyzer
}  // namespace cobalt
