// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_EVENT_VECTOR_ENCODER_H_
#define COBALT_SRC_LOGGER_EVENT_VECTOR_ENCODER_H_

#include "src/lib/statusor/statusor.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt::logger {

lib::statusor::StatusOr<uint64_t> EncodeEventVector(std::vector<uint32_t> event_vector,
                                                    const MetricDefinition &metric_def);

lib::statusor::StatusOr<std::vector<uint32_t>> DecodeEventVector(
    uint64_t encoded_event_vector, const MetricDefinition &metric_def);

// Helper function to extract the number of event codes for MetricDimension.
uint64_t GetNumEventCodes(const MetricDefinition::MetricDimension &metric_dim);

lib::statusor::StatusOr<uint64_t> EncodeEventCodeForDimension(
    uint32_t event_code, const MetricDefinition::MetricDimension &metric_dim);

lib::statusor::StatusOr<uint32_t> DecodeEventCodeForDimension(
    uint64_t encoded_event_code, const MetricDefinition::MetricDimension &metric_dim);

}  // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_EVENT_VECTOR_ENCODER_H_
