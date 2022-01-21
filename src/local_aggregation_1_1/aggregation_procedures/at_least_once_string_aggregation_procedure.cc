// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/aggregation_procedures/at_least_once_string_aggregation_procedure.h"

#include <map>
#include <tuple>

#include "src/lib/statusor/status_macros.h"
#include "src/lib/util/hash.h"
#include "src/logger/encoder.h"
#include "src/pb/observation.pb.h"

namespace cobalt::local_aggregation {

using google::protobuf::Map;
using google::protobuf::uint32;

AtLeastOnceStringAggregationProcedure::AtLeastOnceStringAggregationProcedure(
    const MetricDefinition &metric, const ReportDefinition &report)
    : AggregationProcedure(metric, report),
      is_expedited_(report.expedited_sending()),
      string_buffer_max_(metric.string_buffer_max()) {}

void AtLeastOnceStringAggregationProcedure::UpdateAggregateData(
    const logger::EventRecord &event_record, AggregateData *aggregate_data,
    AggregationPeriodBucket *bucket) {
  Map<uint32, UniqueString> *unique_strings =
      aggregate_data->mutable_unique_strings()->mutable_unique_strings();

  std::string bytes =
      util::FarmhashFingerprint(event_record.event()->string_event().string_value());

  // Check if the current string event value's byte representation has appeared before in
  // the string hashes of the current period bucket, if so, then initilize a UniqueString message if
  // the index of the string hash doesn't exist in the current UniqueString mapping.
  for (int i = 0; i < bucket->string_hashes_size(); i++) {
    if (bucket->string_hashes(i) == bytes) {
      if (!unique_strings->contains(i)) {
        (*unique_strings)[i] = UniqueString();
      }
      return;
    }
  }

  if (bucket->string_hashes_size() < string_buffer_max_) {
    // Add new entry
    (*unique_strings)[bucket->string_hashes_size()] = UniqueString();
    bucket->add_string_hashes(bytes);
  }
}

std::string AtLeastOnceStringAggregationProcedure::DebugString() const {
  return "AT_LEAST_ONCE_STRING";
}

lib::statusor::StatusOr<std::unique_ptr<Observation>>
AtLeastOnceStringAggregationProcedure::GenerateSingleObservation(
    const std::vector<AggregateDataToGenerate> &buckets,
    const std::set<std::vector<uint32_t>> &event_vectors, const util::TimeInfo &time_info) {
  std::set<std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>>>
      data_to_send;
  for (const AggregateDataToGenerate &bucket : buckets) {
    for (const EventCodesAggregateData *aggregate_data : bucket.aggregate_data) {
      std::vector<uint32_t> event_vector(aggregate_data->event_codes().begin(),
                                         aggregate_data->event_codes().end());
      if (!event_vectors.count(event_vector)) {
        continue;
      }

      std::set<uint32_t> unique_strings_indecies;
      for (const auto &[index, unique_string] :
           aggregate_data->data().unique_strings().unique_strings()) {
        if (unique_string.last_day_index() < time_info.day_index) {
          unique_strings_indecies.insert(index);
        }
      }

      if (unique_strings_indecies.empty()) {
        continue;
      }

      std::vector<std::tuple<uint32_t, int64_t>> event_vector_histogram;
      event_vector_histogram.reserve(unique_strings_indecies.size());
      for (const uint32_t &index : unique_strings_indecies) {
        event_vector_histogram.emplace_back(index, 1);
      }

      std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>> data_pt =
          std::tuple(event_vector, event_vector_histogram);
      data_to_send.emplace(std::move(data_pt));
    }
  }

  std::vector<std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>>> data;
  data.reserve(data_to_send.size());

  for (const std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>> &d :
       data_to_send) {
    data.emplace_back(d);
  }

  if (data.empty()) {
    return {nullptr};
  }

  std::vector<std::string> hashes;
  std::set<std::string> seen_hashes;
  for (const AggregateDataToGenerate &bucket : buckets) {
    for (const std::string &hash : bucket.string_hashes) {
      if (!seen_hashes.count(hash)) {
        seen_hashes.insert(hash);
        hashes.push_back(hash);
      }
    }
  }

  return logger::Encoder::EncodeStringHistogramObservation(hashes, data);
}

void AtLeastOnceStringAggregationProcedure::ObservationsCommitted(
    ReportAggregate *aggregate, util::TimeInfo info, uint64_t system_profile_hash) const {
  std::map<uint64_t, std::vector<AggregateDataToGenerate>> data_to_generate =
      GetAggregateDataToGenerate(info, aggregate);
  auto data_to_generate_it = data_to_generate.find(system_profile_hash);
  if (data_to_generate_it == data_to_generate.end()) {
    // This shouldn't happen, since the storage is locked during observation generation, so the
    // return value of GetAggregateDataToGenerate should not have changed from the call in
    // GenerateObservations.
    LOG(ERROR) << "Failed to find the aggregate data for observations that were committed with a "
                  "SystemProfile hash of: "
               << system_profile_hash;
  } else {
    std::vector<AggregateDataToGenerate> buckets = std::move(data_to_generate_it->second);
    const std::set<std::vector<uint32_t>> &event_vectors =
        SelectEventVectorsForObservation(buckets);
    for (AggregateDataToGenerate &bucket : buckets) {
      for (EventCodesAggregateData *aggregate_data : bucket.aggregate_data) {
        std::vector<uint32_t> event_vector(aggregate_data->event_codes().begin(),
                                           aggregate_data->event_codes().end());
        if (!event_vectors.count(event_vector)) {
          continue;
        }

        for (auto &[index, unique_string] :
             *aggregate_data->mutable_data()->mutable_unique_strings()->mutable_unique_strings()) {
          if (unique_string.last_day_index() < info.day_index) {
            unique_string.set_last_day_index(info.day_index);
          }
        }
      }
    }
  }
  util::TimeInfo clean_up_time_info = info;
  if (is_expedited_) {
    // Only cleanup data from before the current day, which can be reused for expedited metrics.
    clean_up_time_info = util::TimeInfo::FromDayIndex(info.day_index - 1);
  }
  AggregationProcedure::ObservationsCommitted(aggregate, clean_up_time_info, system_profile_hash);
}

}  // namespace cobalt::local_aggregation
