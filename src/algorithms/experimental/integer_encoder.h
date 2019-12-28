// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_EXPERIMENTAL_INTEGER_ENCODER_H_
#define COBALT_SRC_ALGORITHMS_EXPERIMENTAL_INTEGER_ENCODER_H_

#include "src/algorithms/experimental/random.h"
#include "src/algorithms/experimental/randomized_response.h"
#include "src/registry/buckets_config.h"

namespace cobalt {

class IntegerEncoder {
 public:
  IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, const IntegerBuckets& buckets, double p);

  IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, int64_t min_int, int64_t max_int,
                 uint32_t partitions, double p);

  uint32_t Encode(int64_t val);

 private:
  std::unique_ptr<config::IntegerBucketConfig> bucket_config_;
  std::unique_ptr<ResponseRandomizer> randomizer_;
};

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_INTEGER_ENCODER_H_
