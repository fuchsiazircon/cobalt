// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_

#include <cstdint>
#include <string>

#include "src/local_aggregation_1.1/local_aggregation.pb.h"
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

  std::unique_ptr<ReportAggregator> Get(const MetricDefinition &metric,
                                        const ReportDefinition &report);

  virtual void AggregateEvent(ReportAggregate *aggregate, const Event &event) = 0;
  virtual std::unique_ptr<Observation2> MaybeGenerateObservation(ReportAggregate *aggregate) = 0;
};

class UnimplementedReportAggregator : public ReportAggregator {
 public:
  explicit UnimplementedReportAggregator(const std::string &name) : name_(name) {}
  ~UnimplementedReportAggregator() override = default;

  void AggregateEvent(ReportAggregate *_aggregate, const Event &_event) override {
    LOG(FATAL) << "AggregateEvent is UNIMPLEMENTED for " << name_;
  }

  std::unique_ptr<Observation2> MaybeGenerateObservation(ReportAggregate *aggregate) override {
    LOG(FATAL) << "MaybeGenerateObservation is UNIMPLEMENTED for " << name_;
  }

 private:
  std::string name_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_REPORT_AGGREGATOR_H_
