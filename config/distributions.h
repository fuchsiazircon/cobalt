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
  static IntegerBucketConfig CreateFromProto(IntegerBuckets int_buckets);

 private:
  explicit IntegerBucketConfig(const std::vector<int64_t>& buckets)
      : buckets_(buckets) {}

  const std::vector<int64_t> buckets_;
};
}
}

#endif  // COBALT_CONFIG_DISTRIBUTIONS_H_
