#include "src/algorithms/experimental/histogram_encoder.h"

#include <tuple>

#include "src/algorithms/experimental/integer_encoder.h"
#include "src/algorithms/experimental/random.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

class HistogramEncoderTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_ = std::make_unique<RandomNumberGenerator>(); }

  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

  std::unique_ptr<IntegerEncoder> MakeDeterministicIntegerEncoder(int64_t max_int,
                                                                  uint32_t partitions) {
    return std::make_unique<IntegerEncoder>(GetGenerator(), /*min_int=*/0, max_int, partitions,
                                            /*p=*/0.0,
                                            /*rounding_strategy=*/IntegerEncoder::kFloor);
  }

  std::unique_ptr<IntegerSumEstimator> MakeIntegerSumEstimatorDiscard(int64_t max_int,
                                                                      uint32_t partitions,
                                                                      double p) {
    return std::make_unique<IntegerSumEstimator>(
        /*min_int=*/0, max_int, partitions, p,
        /*underflow_strategy=*/IntegerSumEstimator::kDiscard,
        /*overflow_strategy=*/IntegerSumEstimator::kDiscard);
  }

  std::unique_ptr<IntegerSumEstimator> MakeIntegerSumEstimatorClamp(int64_t max_int,
                                                                    uint32_t partitions, double p) {
    return std::make_unique<IntegerSumEstimator>(/*min_int=*/0, max_int, partitions, p,
                                                 /*underflow_strategy=*/IntegerSumEstimator::kClamp,
                                                 /*overflow_strategy=*/IntegerSumEstimator::kClamp);
  }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

TEST_F(HistogramEncoderTest, Encode) {
  // Parameters for encoding bucket counts
  int64_t max_count = 5;
  uint32_t partitions = 5;
  auto integer_encoder = MakeDeterministicIntegerEncoder(max_count, partitions);
  // Number of buckets in the top-level histogram
  uint32_t num_buckets = 10;
  auto histogram_encoder = HistogramEncoder(num_buckets, integer_encoder.get());

  std::vector<int64_t> histogram = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded = encoder.Encode(histogram, true);
  for (uint32_t index = 0; index <= max_index; index++) {
    std::cout << index << ", true count = " << histogram[index]
              << ", encoded count = " << encoded[index] << std::endl;
  }
}

TEST_F(HistogramEncoderTest, EncodeWithCoarseIntegerBuckets) {
  // Parameters for encoding bucket counts
  int64_t max_count = 10;
  uint32_t partitions = 5;
  auto integer_encoder = MakeDeterministicIntegerEncoder(max_count, partitions);
  // Number of buckets in the top-level histogram
  uint32_t num_buckets = 10;
  auto histogram_encoder = HistogramEncoder(num_buckets, integer_encoder.get());

  std::vector<int64_t> histogram = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded = encoder.Encode(histogram);
  std::vector<uint32_t> encoded_with_rounding = encoder.Encode(histogram, true);
  for (uint32_t index = 0; index <= max_index; index++) {
    std::cout << index << ", true count = " << histogram[index]
              << ", encoded count = " << encoded[index]
              << ", rounded and encoded count = " << encoded_with_rounding[index] << std::endl;
  }
}

TEST_F(HistogramEncoderTest, EstimateHistogramSumDiscard) {
  // Parameters for estimating integer sums
  int64_t max_count = 10;
  uint32_t partitions = 5;
  auto integer_sum_estimator = MakeIntegerSumEstimatorDiscard(max_count, partitions, /*p=*/0.0);
  // Number of buckets in the top-level histogram
  uint32_t num_buckets = 10;
  auto histogram_encoder = HistogramSumEstimator(num_buckets, integer_sum_estimator.get());

  std::vector<uint32_t> encoded_histogram_1 = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded_histogram_2 = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
  std::vector<uint32_t> encoded_histogram_3 = {4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};

  std::vector<std::vector<uint32_t>> encoded_histograms = {encoded_histogram_1, encoded_histogram_2,
                                                           encoded_histogram_3};

  auto estimate = estimator.ComputeSum(encoded_histograms);
  for (const auto& [sum, underflow_count, overflow_count] : estimated_sum) {
    std::cout << "Sum: " << sum << ", Underflow count: " << underflow_count
              << ", Overflow count:" << overflow_count << std::endl;
  }
}

}  // namespace cobalt
