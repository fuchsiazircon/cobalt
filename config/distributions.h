// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_DISTRIBUTIONS_H_
#define COBALT_CONFIG_DISTRIBUTIONS_H_

#include <memory>

#include "config/metrics.pb.h"

namespace cobalt {
namespace config {

class IntegerBucketConfig {
 public:
  static std::unique_ptr<IntegerBucketConfig> CreateFromProto(
      IntegerBuckets int_buckets);

  uint32_t BucketIndex(int64_t val);

 private:
  explicit IntegerBucketConfig(const std::vector<int64_t>& floors)
      : floors_(floors) {}

  static std::unique_ptr<IntegerBucketConfig> CreateExponential(
      int64_t floor, uint32_t num_buckets, uint32_t initial_step,
      uint32_t step_multiplier);

  static std::unique_ptr<IntegerBucketConfig> CreateLinear(int64_t floor,
                                                           uint32_t num_buckets,
                                                           uint32_t step_size);

  const std::vector<int64_t> floors_;
};
}
}

#endif  // COBALT_CONFIG_DISTRIBUTIONS_H_
