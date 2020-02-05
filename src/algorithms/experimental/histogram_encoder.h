// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_
#define COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_

#include <tuple>

#include "src/algorithms/experimental/integer_encoder.h"
<<<<<<< HEAD
=======
#include "src/algorithms/experimental/random.h"
>>>>>>> [experimental] Approximate OccurrenceWiseHistogramEncoder
#include "src/algorithms/experimental/randomized_response.h"

    namespace cobalt {
  // An encoder that operates on histograms. Each bucket count is independently encoded using a
  // provided IntegerEncoder.
  class BucketWiseHistogramEncoder {
   public:
    // |num_buckets| is the number of histogram buckets, and |integer_encoder| is the IntegerEncoder
    // that should be used to encode each bucket count.
    BucketWiseHistogramEncoder(uint32_t num_buckets, IntegerEncoder* integer_encoder);

    // |histogram| is a vector of length |num_buckets|, where the n-th element is the value for that
    // bucket. Values should be within the bounds that the IntegerEncoder was constructed with. The
    // IntegerEncoder's encoding of the n-th bucket count is the n-th element of the return value.
    std::vector<uint32_t> Encode(const std::vector<int64_t>& histogram);

   private:
    uint32_t num_buckets_;
    IntegerEncoder* integer_encoder_;
  };

  // Estimates the true sum of a collection of histograms, each of which was encoded with a
  // BucketWiseHistogramSumEstimator.
  class BucketWiseHistogramSumEstimator {
   public:
    // |num_buckets| is the number of histogram buckets, and |integer_encoder| is the IntegerEncoder
    // that should be used to compute the approximate sum of the counts for each bucket.
    BucketWiseHistogramSumEstimator(uint32_t num_buckets,
                                    IntegerSumEstimator* integer_sum_estimator);

    // |encoded_histograms| is a vector of encoded histograms, where each encoded histogram is a
    // vector of indices into the bucketing scheme of the IntegerSumEstimator used to construct this
    // HistogramSumEstimator. For each index n in the range [0, |num_buckets| - 1], ComputeSum()
    // returns an unbiased estimate of the sum of the counts in the n-th buckets of the encoded
    // histograms.
    std::vector<double> ComputeSum(const std::vector<std::vector<uint32_t>>& encoded_histograms);

   private:
    uint32_t num_buckets_;
    IntegerSumEstimator* integer_sum_estimator_;
  };

  // An encoder that operates on histograms. Each occurrence of a bucket index is encoded using
  // randomized response on the set of buckets, and the resulting 1-hot histograms are summed to
  // form the encoded histogram.
  class OccurrenceWiseHistogramEncoder {
   public:
    // |num_buckets| is the number of buckets in each input histogram, |max_count| is the maximum
    // count that should be reported for any bucket, and |p| is the noise parameter for each
    // instance of randomized response.
    OccurrenceWiseHistogramEncoder(BitGeneratorInterface<uint32_t>* gen, uint32_t num_buckets,
                                   uint64_t max_count, double p);

    // |histogram| is a vector of length |num_buckets|, where the n-th element is the count for that
    // bucket. Counts should be in the range [0, |max_count|] inclusive; larger bucket counts are
    // clipped to |max_count| before encoding.
    std::vector<uint64_t> Encode(const std::vector<uint64_t>& histogram);

   private:
    uint32_t num_buckets_;
    uint64_t max_count_;
    std::unique_ptr<ResponseRandomizer> randomizer_;
  };

  // An encoder which approximates the output of an OccurrenceWiseHistogramEncoder and requires
  // fewer random samples.
  class BinomialOccurrenceWiseHistogramEncoder {
   public:
    // |num_buckets| is the number of buckets in each input histogram, |max_count| is the maximum
    // count that should be reported for any bucket, and |p| is the noise parameter each instance
    // of randomized response.
    BinomialOccurrenceWiseHistogramEncoder(BitGeneratorInterface<uint32_t>* gen,
                                           uint32_t num_buckets, uint64_t max_count, double p);

    // |histogram| is a vector of length |num_buckets|, where the n-th element is the count for that
    // bucket. Counts should be in the range [0, |max_count|] inclusive; larger bucket counts are
    // clipped to |max_count| before encoding.
    //
    // For each bucket of |histogram|, the value in that position of the output encoded
    // histogram is the sum of two samples from different binomial distributions. Given a true count
    // of C_i for bucket i, and a total mass M of |histogram|, the value in the i-th bucket of the
    // output is the sum of a sample from each of these distributions:
    //
    // (1) Binom(C_i, ( 1 - |p| + (|p| / |num_buckets| ))
    // (2) Binom(M - C_i, ( |p| / |num_buckets| ))
    //
    // Distribution (1) models the contribution from bucket i itself. Distribution (2) models the
    // contribution from all other buckets.
    std::vector<uint64_t> Encode(const std::vector<uint64_t>& histogram);

   private:
    BitGeneratorInterface<uint32_t>* gen_;
    uint32_t num_buckets_;
    uint64_t max_count_;
    double p_;
  };

  // Estimates the true sum of a collection of histograms, each of which was encoded with an
  // OccurrenceWiseHistogramEncoder or BinomialOccurrenceWiseHistogramEncoder.
  class OccurrenceWiseHistogramSumEstimator {
   public:
    // |num_buckets| is the number of histogram buckets, and |p| is a noise parameter. These should
    // be equal to the arguments that were used to construct the OccurrenceWiseHistogramEncoder
    // which produced the encoded histograms.
    explicit OccurrenceWiseHistogramSumEstimator(uint32_t num_buckets, double p);

    // |encoded_histograms| is a vector of encoded histograms produced by an
    // OccurrenceWiseHistogramEncoder. For each index n in the range [0, |num_buckets| - 1],
    // ComputeSum() returns an unbiased estimate of the sum of the counts in the n-th buckets of the
    // encoded histograms.
    std::vector<double> ComputeSum(const std::vector<std::vector<uint64_t>>& encoded_histograms);

   private:
    std::unique_ptr<FrequencyEstimator> frequency_estimator_;
  };

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_HISTOGRAM_ENCODER_H_
