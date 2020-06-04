// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/event_vector_encoder.h"

#include "src/lib/statusor/status_macros.h"
#include "src/lib/statusor/statusor.h"

namespace cobalt::logger {

namespace {

std::vector<uint32_t> GetSortedEventCodes(const MetricDefinition::MetricDimension &metric_dim) {
  std::vector<uint32_t> event_codes;
  for (const auto &[key, value] : metric_dim.event_codes()) {
    event_codes.push_back(key);
  }

  std::sort(event_codes.begin(), event_codes.end());
  return event_codes;
}

}  // namespace

uint64_t GetNumEventCodes(const MetricDefinition::MetricDimension &metric_dim) {
  // If the dimension has a max_event_code, return that + 1
  if (metric_dim.max_event_code() != 0u) {
    return metric_dim.max_event_code() + 1;
  }
  // Otherwise, return the number of keys in event_codes().
  return metric_dim.event_codes_size();
}

lib::statusor::StatusOr<uint64_t> EncodeEventCodeForDimension(
    uint32_t event_code, const MetricDefinition::MetricDimension &metric_dim) {
  if (metric_dim.max_event_code() != 0u) {
    if (event_code > metric_dim.max_event_code()) {
      return util::Status(util::INVALID_ARGUMENT, "event_code is larger than max_event_code.");
    }
    return event_code;
  }

  std::vector<uint32_t> event_codes = GetSortedEventCodes(metric_dim);

  for (uint64_t i = 0; i < event_codes.size(); ++i) {
    if (event_codes[i] == event_code) {
      return i;
    }
  }

  // The MetricDefinition is incompatible with |event_code|.
  return util::Status(util::INVALID_ARGUMENT, "event_code not found in MetricDimension.");
}

lib::statusor::StatusOr<uint32_t> DecodeEventCodeForDimension(
    uint64_t encoded_event_code, const MetricDefinition::MetricDimension &metric_dim) {
  // If there's a max_event_code, just cast.
  if (metric_dim.max_event_code() != 0) {
    if (encoded_event_code > metric_dim.max_event_code()) {
      return util::Status(util::INVALID_ARGUMENT, "event_code not found in MetricDimension.");
    }
    return static_cast<uint32_t>(encoded_event_code);
  }
  if (encoded_event_code >= static_cast<uint64_t>(metric_dim.event_codes_size())) {
    return util::Status(util::INVALID_ARGUMENT, "event_code not found in MetricDimension.");
  }
  // Otherwise, sort event_codes again.
  std::vector<uint32_t> event_codes = GetSortedEventCodes(metric_dim);
  return event_codes[encoded_event_code];
}

lib::statusor::StatusOr<uint64_t> EncodeEventVector(std::vector<uint32_t> event_vector,
                                                    const MetricDefinition &metric_def) {
  if (int(event_vector.size()) != metric_def.metric_dimensions_size()) {
    return util::Status(util::INVALID_ARGUMENT,
                        "event_vector size differs from number of metric dimensions");
  }
  uint64_t multiplier = 1;
  uint64_t result = 0;
  for (size_t i = 0; i < event_vector.size(); ++i) {
    CB_ASSIGN_OR_RETURN(
        uint32_t encoded_event_code,
        EncodeEventCodeForDimension(event_vector[i], metric_def.metric_dimensions(i)));
    result += encoded_event_code * multiplier;
    multiplier *= GetNumEventCodes(metric_def.metric_dimensions(i));
  }

  return result;
}

lib::statusor::StatusOr<std::vector<uint32_t>> DecodeEventVector(
    uint64_t encoded_event_vector, const MetricDefinition &metric_def) {
  std::vector<uint32_t> result;
  uint64_t divisor = 1;
  for (const auto &metric_dim : metric_def.metric_dimensions()) {
    divisor *= GetNumEventCodes(metric_dim);
  }

  for (int i = metric_def.metric_dimensions_size() - 1; i >= 0; --i) {
    divisor /= GetNumEventCodes(metric_def.metric_dimensions(i));
    CB_ASSIGN_OR_RETURN(uint32_t decoded_event_code,
                        DecodeEventCodeForDimension(encoded_event_vector / divisor,
                                                    metric_def.metric_dimensions(i)));
    result.insert(result.begin(), decoded_event_code);
    encoded_event_vector = encoded_event_vector % divisor;
  }

  if (encoded_event_vector > 0) {
    return util::Status(util::INVALID_ARGUMENT,
                        "encoded_event_vector is too large to correspond to an event vector");
  }
  return result;
}

}  // namespace cobalt::logger
