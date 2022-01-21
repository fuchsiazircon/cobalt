// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/aggregation_procedures/at_least_once_string_aggregation_procedure.h"

#include "src/lib/statusor/status_macros.h"
#include "src/logger/encoder.h"
#include "src/pb/observation.pb.h"

namespace cobalt::local_aggregation {

AtLeastOnceStringAggregationProcedure::AtLeastOnceStringAggregationProcedure(
    const MetricDefinition &metric,
    const ReportDefinition &report)
    : AggregationProcedure(metric, report), is_expedited_(report.expedited_sending()) {}

void AtLeastOnceStringAggregationProcedure::UpdateAggregateData(
    const logger::EventRecord &event_record, AggregateData *aggregate_data,
    AggregationPeriodBucket *bucket) {
  StringHistogram *histogram = aggregate_data->mutable_string_histogram();

  std::string bytes =
      util::FarmhashFingerprint(event_record.event()->string_event().string_value());

  for (int i = 0; i < bucket->string_hashes_size(); i++) {
    if (bucket->string_hashes(i) == bytes) {
      (*histogram->mutable_histogram())[i] = 1;
      return;
    }
  }

  if (bucket->string_hashes_size() < string_buffer_max_) {
    // Add new entry
    (*histogram->mutable_histogram())[bucket->string_hashes_size()] = 1;
    bucket->add_string_hashes(bytes);
  }
}

std::string AtLeastOnceStringAggregationProcedure::DebugString() const { return "AT_LEAST_ONCE_STRING"; }

lib::statusor::StatusOr<std::unique_ptr<Observation>>
AtLeastOnceStringAggregationProcedure::GenerateSingleObservation(
    const std::vector<AggregationPeriodBucket *> &buckets,
    const std::set<std::vector<uint32_t>> &event_vectors, const util::TimeInfo &time_info) {
  std::set<std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>>> data_to_send;
  for (const AggregationPeriodBucket *bucket : buckets) {
    for (const EventCodesAggregateData &aggregate_data : bucket->by_event_code()) {
      std::vector<uint32_t> event_codes(aggregate_data.event_codes().begin(),
                                         aggregate_data.event_codes().end());
      if (!event_vectors.count(event_codes)) {
        continue;
      }
      if (aggregate_data.data().at_least_once().last_day_index() >= time_info.day_index) {
        continue;
      }

      const StringHistogram &histogram = aggregate_data.data().string_histogram();
      std::vector<std::tuple<uint32_t, int64_t>> event_code_histogram;
      for (const auto &[index, count] : histogram.histogram()) {
        event_code_histogram.emplace_back(index, count);
      }

      data_to_send.emplace(event_codes, event_code_histogram);
    }
  }

  std::vector<std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>>> data;
  data.reserve(data_to_send.size());

  for (std::tuple<std::vector<uint32_t>, std::vector<std::tuple<uint32_t, int64_t>>> &d : data_to_send) {
    data.emplace_back(std::move(d));
  }

  if (data.empty()) {
    return {nullptr};
  }

  std::set<std::string> hashes_set;
  for (const AggregationPeriodBucket *bucket : buckets) {
    for (const auto &hash : bucket->string_hashes()) {
      hashes_set.insert(hash);
    }
  }

  std::vector<std::string> hashes(hashes_set.begin(), hashes_set.end());

  return logger::Encoder::EncodeStringHistogramObservation(hashes, data);
}

void AtLeastOnceStringAggregationProcedure::ObservationsCommitted(ReportAggregate *aggregate,
                                                            util::TimeInfo info) const {
  std::vector<AggregationPeriodBucket *> buckets =
      GetAggregationPeriodBucketsToGenerate(info, aggregate);
  const std::set<std::vector<uint32_t>> &event_vectors = SelectEventVectorsForObservation(buckets);
  for (AggregationPeriodBucket *bucket : buckets) {
    for (EventCodesAggregateData &aggregate_data : *bucket->mutable_by_event_code()) {
      std::vector<uint32_t> event_vector(aggregate_data.event_codes().begin(),
                                         aggregate_data.event_codes().end());
      if (!event_vectors.count(event_vector)) {
        continue;
      }
      if (!aggregate_data.data().at_least_once().at_least_once()) {
        continue;
      }
      if (aggregate_data.data().at_least_once().last_day_index() >= info.day_index) {
        continue;
      }
      aggregate_data.mutable_data()->mutable_at_least_once()->set_last_day_index(info.day_index);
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
