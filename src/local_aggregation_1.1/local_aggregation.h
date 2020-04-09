// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATION_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATION_H_

#include "src/lib/util/file_system.h"
#include "src/local_aggregation_1.1/local_aggregate_storage.h"
#include "src/local_aggregation_1.1/observation_generator.h"
#include "src/logger/encoder.h"
#include "src/logger/event_record.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context_factory.h"
#include "src/public/cobalt_config.h"

namespace cobalt::local_aggregation {

class LocalAggregation {
 public:
  LocalAggregation(const CobaltConfig &cfg,
                   logger::ProjectContextFactory *global_project_context_factory,
                   util::FileSystem *fs, const logger::Encoder *encoder,
                   const logger::ObservationWriter *observation_writer);

  void Start(std::unique_ptr<util::SystemClockInterface> clock);

  void AddEvent(const logger::EventRecord &event_record);

 private:
  LocalAggregateStorage aggregate_storage_;
  ObservationGenerator observation_generator_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_LOCAL_AGGREGATION_H_
