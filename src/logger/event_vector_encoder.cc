// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/event_vector_encoder.h"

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

}  // namespace cobalt::logger
