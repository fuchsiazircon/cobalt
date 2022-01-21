// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/aggregation_procedures/at_least_once_string_aggregation_procedure.h"

#include <tuple>

#include "src/lib/statusor/status_macros.h"
#include "src/lib/util/hash.h"
#include "src/logger/encoder.h"
#include "src/pb/observation.pb.h"

namespace cobalt::local_aggregation {

AtLeastOnceStringAggregationProcedure::AtLeastOnceStringAggregationProcedure(
    const MetricDefinition &metric, const ReportDefinition &report)
    : AggregationProcedure(metric, report),
      is_expedited_(report.expedited_sending()),
      string_buffer_max_(metric.string_buffer_max()) {}

void AtLeastOnceStringAggregationProcedure::UpdateAggregateData(
    const logger::EventRecord &event_record, AggregateData *aggregate_data,
    AggregationPeriodBucket *bucket) {
  UniqueStrings *unique_strings = aggregate_data->mutable_unique_strings();

  std::string bytes =
      util::FarmhashFingerprint(event_record.event()->string_event().string_value());

  for (int i = 0; i < bucket->string_hashes_size(); i++) {
    if (bucket->string_hashes(i) == bytes) {
      // UniqueString *unique_string = new UniqueString();
      (*unique_strings->mutable_unique_strings())[i] = UniqueString::default_instance();
      return;
    }
  }

  if (bucket->string_hashes_size() < string_buffer_max_) {
    // Add new entry
    // UniqueString *unique_string = new UniqueString();
    (*unique_strings->mutable_unique_strings())[bucket->string_hashes_size()] =
        UniqueString::default_instance();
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

      std::map<uint32_t, UniqueString> unique_strings_map;
      for (const auto &unique_string_pair :
           aggregate_data->data().unique_strings().unique_strings()) {
        if (unique_string_pair.second.last_day_index() < time_info.day_index) {
          unique_strings_map.emplace(unique_string_pair.first, unique_string_pair.second);
        }
      }

      if (unique_strings_map.empty()) {
        continue;
      }

      std::vector<std::tuple<uint32_t, int64_t>> event_vector_histogram;
      event_vector_histogram.reserve(unique_strings_map.size());
      for (const auto &unique_string_pair : unique_strings_map) {
        event_vector_histogram.emplace_back(unique_string_pair.first, 1);
      }

      data_to_send.emplace(event_vector, event_vector_histogram);
    }
  }

  std::vector<std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>>> data;
  data.reserve(data_to_send.size());

  for (const auto &d : data_to_send) {
    data.emplace_back(d);
  }

  if (data.empty()) {
    return {nullptr};
  }

  std::vector<std::string> hashes;
  std::set<std::string> seen_hashes;
  for (const AggregateDataToGenerate &bucket : buckets) {
    for (const auto &hash : bucket.string_hashes) {
      if (!seen_hashes.count(hash)) {
        seen_hashes.insert(hash);
        hashes.push_back(hash);
      }
    }
  }

  return logger::Encoder::EncodeStringHistogramObservation(hashes, data);
}

void AtLeastOnceStringAggregationProcedure::ObservationsCommitted(ReportAggregate *aggregate,
                                                                  util::TimeInfo info) const {
  std::vector<AggregateDataToGenerate> buckets = GetAggregateDataToGenerate(info, aggregate);
  const std::set<std::vector<uint32_t>> &event_vectors = SelectEventVectorsForObservation(buckets);
  for (AggregateDataToGenerate &bucket : buckets) {
    for (EventCodesAggregateData *aggregate_data : bucket.aggregate_data) {
      std::vector<uint32_t> event_vector(aggregate_data->event_codes().begin(),
                                         aggregate_data->event_codes().end());
      if (!event_vectors.count(event_vector)) {
        continue;
      }

      for (auto &unique_string_pair :
           *aggregate_data->mutable_data()->mutable_unique_strings()->mutable_unique_strings()) {
        if (unique_string_pair.second.last_day_index() < info.day_index) {
          unique_string_pair.second.set_last_day_index(info.day_index);
        }
      }
    }
  }
  util::TimeInfo clean_up_time_info = info;
  if (is_expedited_) {
    // Only cleanup data from before the current day, which can be reused for expedited metrics.
    clean_up_time_info = util::TimeInfo::FromDayIndex(info.day_index - 1);
  }
  AggregationProcedure::ObservationsCommitted(aggregate, clean_up_time_info);
}

}  // namespace cobalt::local_aggregation
