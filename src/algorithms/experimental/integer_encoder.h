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

  uint32_t Encode(int64_t val, bool random_round = false);

 private:
  uint32_t RandomRound(int64_t val, uint32_t bucket_index);

  BitGeneratorInterface<uint32_t>* gen_;
  std::unique_ptr<config::IntegerBucketConfig> bucket_config_;
  std::unique_ptr<ResponseRandomizer> randomizer_;
};

class IntegerSumEstimator {
 public:
  IntegerSumEstimator(const IntegerBuckets& buckets, double p);

  IntegerSumEstimator(int64_t min_int, int64_t max_int, uint32_t partitions, double p);

  std::pair<double, double> ComputeSum(const std::vector<uint32_t>& encoded_vals);

 private:
  void GetBucketMultipliers(std::vector<double>* multipliers);

  double Debias(int64_t value, uint64_t input_size);

  double StdErr(uint64_t input_size, int64_t total);

  std::unique_ptr<config::IntegerBucketConfig> bucket_config_;
  std::unique_ptr<FrequencyEstimator> frequency_estimator_;
  std::vector<double> multipliers_;
  double p_;
};

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_INTEGER_ENCODER_H_
