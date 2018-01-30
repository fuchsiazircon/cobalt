// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_BUCKETS_H_
#define COBALT_CONFIG_BUCKETS_H_

#include <memory>

#include "config/metrics.pb.h"

namespace cobalt {
namespace config {

// IntegerBucketConfig implements the logic described by an IntegerBucket.
// See metrics.proto.
class IntegerBucketConfig {
 public:
  // Constructs and returns an instance of IntegerBucketConfig based on the
  // provided IntegerBuckets proto message.
  // If it fails, it will log an error message and the returned pointer will be
  // null.
  static std::unique_ptr<IntegerBucketConfig> CreateFromProto(
      const IntegerBuckets& int_buckets);

  // Maps an integer value to a bucket index.
  uint32_t BucketIndex(int64_t val) const;

 private:
  // Constructs an IntegerBucketConfig with the specified floors. See floors_.
  explicit IntegerBucketConfig(const std::vector<int64_t>& floors)
      : floors_(floors) {}

  // Creates a bucket with exponentially-sized buckets.
  // See ExponentialIntegerBuckets in metrics.proto.
  // If it fails, it will log an error message and the returned pointer will be
  // null.
  static std::unique_ptr<IntegerBucketConfig> CreateExponential(
      int64_t floor, uint32_t num_buckets, uint32_t initial_step,
      uint32_t step_multiplier);

  // Creates a bucket with identically-sized buckets.
  // See LinearIntegerBuckets in metrics.proto.
  // If it fails, it will log an error message and the returned pointer will be
  // null.
  static std::unique_ptr<IntegerBucketConfig> CreateLinear(int64_t floor,
                                                           uint32_t num_buckets,
                                                           uint32_t step_size);

  // floors_ are the floors of the buckets.
  // Bucket 0 is [min_int64, floors_[0]).
  // Bucket floors_.size() is [floors_[floors_.size()-1], max_int64].
  // Otherwise, bucket i is defined as [floors_[i-1], floors_[i]).
  const std::vector<int64_t> floors_;
};
}
}

#endif  // COBALT_CONFIG_DISTRIBUTIONS_H_
