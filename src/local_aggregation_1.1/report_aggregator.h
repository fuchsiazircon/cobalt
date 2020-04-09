// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_

#include <cstdint>
#include <string>

#include "src/local_aggregation_1.1/local_aggregation.pb.h"
#include "src/logger/encoder.h"
#include "src/logger/event_record.h"
#include "src/logging.h"
#include "src/pb/event.pb.h"
#include "src/pb/observation2.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::local_aggregation {

class ReportAggregator {
 public:
  ReportAggregator() = default;
  virtual ~ReportAggregator() = default;

  static std::unique_ptr<ReportAggregator> Get(const MetricDefinition &metric,
                                               const ReportDefinition &report);

  virtual void AggregateEvent(ReportAggregate *aggregate,
                              const logger::EventRecord &event_record) = 0;
  virtual std::unique_ptr<logger::Encoder::Result> MaybeGenerateObservation(
      ReportAggregate *aggregate, const logger::Encoder *encoder) = 0;
};

class UnimplementedReportAggregator : public ReportAggregator {
 public:
  explicit UnimplementedReportAggregator(const std::string &name) : name_(name) {}
  ~UnimplementedReportAggregator() override = default;

  void AggregateEvent(ReportAggregate *_aggregate,
                      const logger::EventRecord &_event_record) override {
    LOG(FATAL) << "AggregateEvent is UNIMPLEMENTED for " << name_;
  }

  virtual std::unique_ptr<logger::Encoder::Result> MaybeGenerateObservation(
      ReportAggregate *aggregate, const logger::Encoder *encoder) override {
    LOG(FATAL) << "MaybeGenerateObservation is UNIMPLEMENTED for " << name_;
  }

 private:
  std::string name_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_
