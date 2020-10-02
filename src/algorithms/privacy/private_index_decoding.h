// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_PRIVACY_PRIVATE_INDEX_DECODING_H_
#define COBALT_SRC_ALGORITHMS_PRIVACY_PRIVATE_INDEX_DECODING_H_

#include <google/protobuf/repeated_field.h>

#include "src/lib/util/status.h"
#include "src/pb/observation.pb.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt {

// Populates |event_vector| with the event vector which corresponds to |index| according to the
// contents of |metric_dimensions| and returns an OK status, or returns an error status if |index|
// does not represent a valid event vector according to |metric_dimensions|.
util::Status DecodePrivateIndexAsEventVector(
    uint64_t index,
    const google::protobuf::RepeatedPtrField<MetricDefinition::MetricDimension>& metric_dimensions,
    std::vector<uint32_t>* event_vector);

// Populates |event_vector| and |integer_value| with the event vector and integer value which
// correspond to |index| according to |metric_dimensions|, |min_value|, |max_value|, and
// |num_index_points|, or returns an error status if |index| does not represent a valid
// (event_vector, integer_value) pair.
util::Status DecodePrivateIndexAsInteger(
    uint64_t index,
    const google::protobuf::RepeatedPtrField<MetricDefinition::MetricDimension>& metric_dimensions,
    int64_t min_value, int64_t max_value, uint64_t num_index_points,
    std::vector<uint32_t>* event_vector, int64_t* integer_value);

// Populates |event_vector| and |sum_and_count| with the event vector and SumAndCount which
// correspond to |index| according to |metric_dimensions|, |min_value|, |max_value|, |max_count| and
// |num_index_points|, or returns an error status if |index| does not represent a valid
// (event_vector, sum_and_count) pair.
//
// Given a collection of SumAndCounts populated by DecodePrivateIndexAsSumAndCount(), the |sum|
// fields and |count| fields may be summed independently over the collection to get the global sum
// and count.
//
// After a successful call, |sum_and_count| will be a SumAndCount message with either its |sum| or
// |count| field, or both, equal to zero. If |index| represents a count, then
// DecodePrivateIndexAsSumAndCount() sets the |count| field of |sum_and_count| to that value, and
// the |sum| value to zero. Likewise, if |index| represents a sum, then the |sum| field is set to
// the corresponding value and |count| is set to zero. If |index| represents either a sum with value
// 0 or a count with value 0, then both fields of |sum_and_count| are set to 0.
util::Status DecodePrivateIndexAsSumAndCount(
    uint64_t index,
    const google::protobuf::RepeatedPtrField<MetricDefinition::MetricDimension>& metric_dimensions,
    int64_t min_value, int64_t max_value, uint64_t max_count, uint64_t num_index_points,
    std::vector<uint32_t>* event_vector, SumAndCountObservation::SumAndCount* sum_and_count);

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_PRIVACY_PRIVATE_INDEX_DECODING_H_
