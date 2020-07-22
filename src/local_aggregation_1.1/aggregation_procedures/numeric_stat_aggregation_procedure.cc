// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/aggregation_procedures/numeric_stat_aggregation_procedure.h"

#include <algorithm>
#include <limits>

#include "src/lib/statusor/status_macros.h"
#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/pb/observation.pb.h"
#include "src/registry/packed_event_codes.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::local_aggregation {

NumericStatAggregationProcedure::NumericStatAggregationProcedure(const ReportDefinition &report)
    : AggregationProcedure(report) {}

bool NumericStatAggregationProcedure::IsDaily() const {
  switch (report_type()) {
    case ReportDefinition::UNIQUE_DEVICE_HISTOGRAMS:
    case ReportDefinition::UNIQUE_DEVICE_NUMERIC_STATS:
      return true;
    case ReportDefinition::HOURLY_VALUE_HISTOGRAMS:
    case ReportDefinition::HOURLY_VALUE_NUMERIC_STATS:
      return false;
    default:
      LOG(ERROR) << "Unexpected report_type for NumericStatAggregationProcedure: " << report_type()
                 << ". Defaulting to IsDaily=true.";
      return true;
  }
}

void NumericStatAggregationProcedure::UpdateAggregate(const logger::EventRecord &event_record,
                                                      ReportAggregate *aggregate) {
  EventCodeAggregate *time_period_aggregate = GetEventCodeAggregate(event_record, aggregate);

  // TODO(fxbug.dev/53775): Handle the case where event_record is malformed.
  AggregateData &data_to_update =
      (*time_period_aggregate->mutable_by_event_code())[config::PackEventCodes(
          event_record.event()->integer_event().event_code())];

  int64_t value = event_record.event()->integer_event().value();
  switch (procedure()) {
    case ReportDefinition::SUM_PROCEDURE:
      data_to_update.set_integer_value(data_to_update.integer_value() + value);
      break;
    case ReportDefinition::MIN_PROCEDURE:
      if (data_to_update.aggregation_procedure_case() == AggregateData::kIntegerValue) {
        data_to_update.set_integer_value(std::min(data_to_update.integer_value(), value));
      } else {
        data_to_update.set_integer_value(value);
      }
      break;
    case ReportDefinition::MAX_PROCEDURE:
      if (data_to_update.aggregation_procedure_case() == AggregateData::kIntegerValue) {
        data_to_update.set_integer_value(std::max(data_to_update.integer_value(), value));
      } else {
        data_to_update.set_integer_value(value);
      }
      break;
    case ReportDefinition::MEAN: {
      SumAndCount *sum_and_count = data_to_update.mutable_sum_and_count();
      sum_and_count->set_sum(sum_and_count->sum() + value);
      sum_and_count->set_count(sum_and_count->count() + 1);
    } break;
    case ReportDefinition::MEDIAN:
    case ReportDefinition::PERCENTILE_N:
      data_to_update.mutable_integer_values()->add_value(value);
      break;
    default:
      LOG(ERROR) << "Unexpected aggregation procedure. Nothing will be collected";
  }
}

std::string NumericStatAggregationProcedure::DebugString() const { return "NUMERIC_STAT"; }

lib::statusor::StatusOr<std::unique_ptr<Observation>>
NumericStatAggregationProcedure::GenerateSingleObservation(
    const logger::Encoder *encoder, const std::vector<EventCodeAggregate *> &aggregates) {
  std::map<uint64_t, std::vector<const AggregateData *>> aggregates_by_event_code;

  for (const auto *aggregate : aggregates) {
    for (const auto &[packed_event_vector, aggregate] : aggregate->by_event_code()) {
      aggregates_by_event_code[packed_event_vector].push_back(&aggregate);
    }
  }

  std::vector<std::tuple<std::vector<uint32_t>, int64_t>> data;
  int64_t value;
  for (auto [packed_event_vector, aggregates] : aggregates_by_event_code) {
    switch (procedure()) {
      case ReportDefinition::SUM_PROCEDURE:
        value = 0;
        for (const auto *aggregate : aggregates) {
          value += aggregate->integer_value();
        }
        break;
      case ReportDefinition::MIN_PROCEDURE:
        value = std::numeric_limits<int64_t>::max();
        for (const auto *aggregate : aggregates) {
          value = std::min(value, aggregate->integer_value());
        }
        break;
      case ReportDefinition::MAX_PROCEDURE:
        value = std::numeric_limits<int64_t>::min();
        for (const auto *aggregate : aggregates) {
          value = std::max(value, aggregate->integer_value());
        }
        break;
      case ReportDefinition::MEAN: {
        int64_t sum = 0;
        uint32_t count = 0;
        for (const auto *aggregate : aggregates) {
          sum += aggregate->sum_and_count().sum();
          count += aggregate->sum_and_count().count();
        }
        value = sum / count;
      } break;
      case ReportDefinition::MEDIAN:
      case ReportDefinition::PERCENTILE_N: {
        std::vector<int64_t> values;
        for (const auto *aggregate : aggregates) {
          values.insert(values.end(), aggregate->integer_values().value().begin(),
                        aggregate->integer_values().value().end());
        }

        sort(values.begin(), values.end());
        if (procedure() == ReportDefinition::MEDIAN) {
          if (values.size() % 2 == 0) {
            value = (values[values.size() / 2 - 1] + values[values.size() / 2]) / 2;
          } else {
            value = values[values.size() / 2];
          }
        } else {
          // PERCENTILE_N
          auto index = static_cast<uint32_t>((static_cast<double>(percentile_n()) / 100.0) *
                                             static_cast<double>(values.size()));
          value = values[index];
        }
        break;
      }
      default:
        LOG(ERROR) << "Unexpected aggregation procedure. Nothing will be reported";
        continue;
    }

    data.emplace_back(std::make_tuple(config::UnpackEventCodes(packed_event_vector), value));
  }

  return encoder->EncodeIntegerObservation(data);
}

}  // namespace cobalt::local_aggregation
