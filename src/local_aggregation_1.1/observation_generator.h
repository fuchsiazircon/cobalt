// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_1_1_OBSERVATION_GENERATOR_H_
#define COBALT_SRC_LOCAL_AGGREGATION_1_1_OBSERVATION_GENERATOR_H_

#include "src/local_aggregation_1.1/local_aggregate_storage.h"
#include "src/logger/encoder.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context_factory.h"
#include "src/logger/status.h"

namespace cobalt::local_aggregation {

class ObservationGenerator {
 public:
  ObservationGenerator(LocalAggregateStorage* aggregate_storage, const logger::Encoder* encoder,
                       const logger::ProjectContextFactory* global_project_context_factory,
                       const logger::ObservationWriter* observation_writer);

  logger::Status GenerateObservations();

 private:
  LocalAggregateStorage* aggregate_storage_;
  const logger::Encoder* encoder_;
  const logger::ProjectContextFactory* global_project_context_factory_;
  const logger::ObservationWriter* observation_writer_;
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_1_1_OBSERVATION_GENERATOR_H_
