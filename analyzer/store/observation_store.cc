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

#include <glog/logging.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/store/store.h"

#include "./observation.pb.h"

namespace cobalt {
namespace analyzer {

namespace {
// Returns the row key that encapsulates the given data.
std::string RowKey(uint32_t customer_id, uint32_t project_id,
                   uint32_t metric_id, uint32_t day_index, int64_t time,
                   uint32_t random) {
  std::string out(128, 0);

  // TODO(bittau): the key should be binary (e.g., a big-endian encoding of the
  // struct representing the key).  Right now it's human readable for easy
  // debugging.
  snprintf(&out[0], sizeof(out), "%.10u:%.10u:%.10u:%.10u:%.20lu:%.10u",
           customer_id, project_id, metric_id, day_index, time, random);

  return out;
}

// Returns the lexicographcially least row key for rows with the given
// data.
std::string RangeStartKey(uint32_t customer_id, uint32_t project_id,
                          uint32_t metric_id, uint32_t day_index) {
  return RowKey(customer_id, project_id, metric_id, day_index, 0, 0);
}

// Returns the lexicographcially least row key that is greater than all row
// keys for rows with the given metadata, if day_index < UINT32_MAX. In the case
// that |day_index| = UINT32_MAX, returns the lexicographically least row key
// that is greater than all row keys for rows with the given values of
// the other parameters.
std::string RangeLimitKey(uint32_t customer_id, uint32_t project_id,
                          uint32_t metric_id, uint32_t day_index) {
  if (day_index < UINT32_MAX) {
    return RowKey(customer_id, project_id, metric_id, day_index + 1, 0, 0);
  } else {
    // UINT32_MAX is already greater than all valid values of day_index.
    return RowKey(customer_id, project_id, metric_id, UINT32_MAX, 0, 0);
  }
}

// Generates a new row key for a row with the given data.
std::string GenerateNewRowKey(const ObservationMetadata& metadata) {
  // TODO(rudominer) Set these value.
  int64_t current_time = 0;
  int64_t random = 0;
  return RowKey(metadata.customer_id(), metadata.project_id(),
                metadata.metric_id(), metadata.day_index(), current_time,
                random);
}

// Returns the day_index encoded by |row_key|.
uint32_t DayIndexFromRowKey(const std::string& row_key) {
  // TODO(rudominer) Implement this.
  return 0;
}

bool ParseEncryptedObservationPart(ObservationPart* observation_part,
                                   std::string bytes) {
  // TODO(rudominer) Arrange for ObservationParts to be encrypted.
  return observation_part->ParseFromString(bytes);
}
}  // namespace

// Constructs an ObservationStore that wraps the given underlying data |store|.
ObservationStore::ObservationStore(std::shared_ptr<Store> store)
    : store_(store) {}

// Adds an Observation and its metadata to the store.
Status ObservationStore::AddObservation(const ObservationMetadata& metadata,
                                        const Observation& observation) {
  std::string row_key = GenerateNewRowKey(metadata);
  std::vector<std::string> part_names;
  std::vector<std::string> serialized_observation_parts;
  for (const auto& pair : observation.parts()) {
    part_names.emplace_back(pair.first);
    serialized_observation_parts.emplace_back();
    // TODO(rudominer) It is inefficient to have to re-serialize (and
    // re-encrypt?) here. A better solution might be to have EncryptedMessage
    // contain separately encrypted ObservationParts that could then be
    // serialized directly.
    pair.second.SerializeToString(&serialized_observation_parts.back());
  }
  return store_->WriteRow(Store::kObservations, std::move(row_key),
                          std::move(part_names),
                          std::move(serialized_observation_parts));
}

ObservationStore::QueryResponse ObservationStore::QueryObservations(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    uint32_t start_day_index, uint32_t end_day_index,
    std::vector<std::string> parts, size_t max_results,
    std::string pagination_token) {
  std::string start_row;
  bool inclusive = true;
  if (!pagination_token.empty()) {
    // The pagination token should be the row key of the last row returned the
    // previous time this method was invoked.
    start_row.swap(pagination_token);
    inclusive = false;
  } else {
    start_row =
        RangeStartKey(customer_id, project_id, metric_id, start_day_index);
  }

  std::string limit_row =
      RangeLimitKey(customer_id, project_id, metric_id, end_day_index);

  Store::ReadResponse read_response =
      store_->ReadRows(Store::kObservations, std::move(start_row), inclusive,
                       std::move(limit_row), std::move(parts), max_results);

  ObservationStore::QueryResponse query_response;
  query_response.status = read_response.status;
  if (query_response.status != kOK) {
    return query_response;
  }

  for (Store::Row row : read_response.rows) {
    query_response.results.emplace_back();
    auto& query_result = query_response.results.back();
    query_result.day_index = DayIndexFromRowKey(row.key);
    for (Store::ColumnValue column_value : row.column_values) {
      auto insert_result = query_result.observation.mutable_parts()->insert(
          google::protobuf::Map<std::string, ObservationPart>::value_type(
              column_value.name, ObservationPart()));
      DCHECK(insert_result.second);
      auto& observation_part = insert_result.first->second;
      if (!ParseEncryptedObservationPart(&observation_part,
                                         column_value.value)) {
        query_response.status = kOperationFailed;
        return query_response;
      }
    }
  }
  if (read_response.more_available) {
    if (read_response.rows.empty()) {
      // There Read operation indicated that there were more rows available yet
      // it did not return even one row. In this pathological case we return
      // an error.
      query_response.status = kOperationFailed;
      return query_response;
    }
    size_t last_index = read_response.rows.size() - 1;
    query_response.pagination_token.swap(read_response.rows[last_index].key);
  }

  return query_response;
}

}  // namespace analyzer
}  // namespace cobalt
