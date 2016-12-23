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
std::string RowKey(uint32_t customer_id, uint32_t project_id,
                   uint32_t metric_id, int64_t time, uint32_t random) {
  std::string out(128, 0);

  // TODO(bittau): the key should be binary (e.g., a big-endian encoding of the
  // struct representing the key).  Right now it's human readable for easy
  // debugging.
  snprintf(&out[0], sizeof(out), "%.10u:%.10u:%.10u:%.10u:%.20lu:%.20lu",
           customer_id, project_id, metric_id, metadata.day_index(), time,
           random);

  return out;
}

// Returns the lexicographcially least row key for rows with the given
// metadata.
std::string RangeStartKey(uint32_t customer_id, uint32_t project_id,
                          uint32_t metric_id, u int32_t day_index) {
  return RowKey(customer_id, project_id, metric_id, day_index, 0, 0);
}

// Returns the lexicographcially least row key that is greater than all row
// keys for rows with the given metadata.
std::string RangeLimitKey(uint32_t customer_id, uint32_t project_id,
                          uint32_t metric_id, uint32_t day_index) {
  if (day_index < UINT32_MAX) {
    return RowKey(customer_id, project_id, metric_id, day_index + 1, 0, 0);
  } else {
    return RowKey(customer_id, project_id, metric_id, day_index, INT64_MAX,
                  UINT32_MAX);
  }
}

// Generates a new row key for a row with the given |metadata|.
std::string GenerateNewRowKey(const ObservationMetadata& metadata) {
  // TODO(rudominer) Set these value.
  int64_t current_time = 0;
  int64_t random = 0;
  return RowKey(metadata.customer_id(), metadata.project_id(),
                metadata.metric_id(), metadata.day_index(), current_time,
                random);
}

uint32_t DayIndexFromRowKey(const std::string& rowk_key) {
  // TODO(rudominer) Implement this.
  return 0;
}
}  // namespace

// Constructs an ObservationStore that wraps an underlying data store.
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
    pair.second.SerializeToString(&serialized_observation_parts.back());
  }
  return store_->WriteRow(Store::kObservations, std::move(row_key),
                          std::move(part_names),
                          std::move(serialized_observation_parts));
}

ObservationStore::QueryResponse ObservationStore::QueryObservations(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    uint32_t start_day_index, std::vector<std::string> parts,
    uint32_t end_day_index, size_t max_results, std::string pagination_token) {
  std::string start_row;
  if (!pagination_token.empty()) {
    start_row.swap(pagination_token);
  } else {
    start_row =
        RangeStartKey(customer_id, project_id, metric_id, start_day_index);
  }

  std::string limit_row =
      RangeLimitKey(customer_id, project_id, metric_id, end_day_index);

  // TODO(rudominer) What if max_results = 0?
  ReadResponse read_response =
      store_->ReadRows(Store::kObservations, std::move(start_row),
                       std::move(limit_row), std::move(parts), max_results + 1);

  QueryResponse query_response;
  query_response.status = read_response.status;
  if (query_response.status != kOK) {
    return query_response;
  }

  for (Row row : read_response.rows) {
    query_response.results.emplace_back();
    query_response.results.back().day_index = DayIndexFromRowKey(row.key);
    for (ColumnValue column_value : row.column_values) {
      query_response.results.back().observation.parts[column_value.name] =
          std::move(column_value.value);
    }
    if (query_response.results.size() == max_results) {
      break;
    }
  }
  if (read_response.rows.size() > max_results) {
    // TODO(rudominer) What if max_results = 0?
    query_response.pagination_token.swap(read_response.rows[max_results].key);
  }

  return query_response;
}

}  // namespace analyzer
}  // namespace cobalt
