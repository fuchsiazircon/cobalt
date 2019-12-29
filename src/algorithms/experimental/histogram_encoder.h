// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_
#define COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_

#include "src/algorithms/experimental/integer_encoder.h"
#include "src/algorithms/experimental/random.h"

namespace cobalt {

class HistogramEncoder {
 public:
  HistogramEncoder(BitGeneratorInterface<uint32_t>* gen, uint32_t max_index, int64_t max_count,
                   uint32_t partitions, double p);

  std::vector<uint32_t> Encode(const std::vector<int64_t>& histogram, bool random_round = false);

 private:
  uint32_t max_index_;
  std::unique_ptr<IntegerEncoder> integer_encoder_;
};

class HistogramSumEstimator {
 public:
  HistogramSumEstimator(uint32_t max_index, int64_t max_count, uint32_t partitions, double p);

  std::vector<std::pair<double, double>> ComputeSum(
      const std::vector<std::vector<uint32_t>>& encoded_histograms);

 private:
  uint32_t max_index_;
  std::unique_ptr<IntegerSumEstimator> integer_sum_estimator_;
};

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_
