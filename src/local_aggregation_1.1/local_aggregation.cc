// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregation.h"

#include "src/logger/project_context_factory.h"

namespace cobalt::local_aggregation {

LocalAggregation::LocalAggregation(const CobaltConfig &cfg,
                                   logger::ProjectContextFactory *global_project_context_factory,
                                   util::FileSystem *fs, const logger::Encoder *encoder,
                                   const logger::ObservationWriter *observation_writer)
    : aggregate_storage_(cfg.local_aggregate_store_dir, fs) {}

}  // namespace cobalt::local_aggregation
