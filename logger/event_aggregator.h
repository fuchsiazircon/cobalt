// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_EVENT_AGGREGATOR_H_
#define COBALT_LOGGER_EVENT_AGGREGATOR_H_

#include <string>

#include "./event.pb.h"
#include "./local_aggregation.pb.h"
#include "./logging.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"
#include "logger/encoder.h"
#include "logger/event_record.h"
#include "logger/observation_writer.h"
#include "logger/status.h"
#include "util/clock.h"

namespace cobalt {
namespace logger {

class EventAggregator {
 public:
  EventAggregator(const Encoder* encoder,
                  const ObservationWriter* observation_writer,
                  LocalAggregateStore* local_aggregate_store);

  Status UpdateAggregationConfigs(
      std::map<std::string, AggregationConfig> configs);

  Status UpdateActivityAggregation(const std::string& store_key,
                                   Event* event) const;

  Status GenerateObservations(uint32_t day_index);

 private:
  friend class LoggerTest;

  const std::string MakeStoreKey(const std::string project,
                                 const MetricDefinition& metric,
                                 const ReportDefinition& report) const;

  Status GenerateActivityObservations(
      ::google::protobuf::Map<::google::protobuf::uint32, DailyAggregates>*
          aggregates_by_day_index,
      const ReportDefinition* report, const MetricRef metric_ref,
      const uint32_t final_day_index,
      const uint32_t max_event_type_index) const;

  Status GenerateSingleActivityObservation(const MetricRef metric_ref,
                                           const ReportDefinition* report,
                                           const uint32_t final_day_index,
                                           const uint32_t event_type_index,
                                           const uint32_t max_event_type_index,
                                           bool was_active,
                                           uint32_t window_size) const;

  const Encoder* encoder_;
  const ObservationWriter* observation_writer_;
  LocalAggregateStore* local_aggregate_store_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_EVENT_AGGREGATOR_H_
