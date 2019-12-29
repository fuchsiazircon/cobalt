#include "src/algorithms/experimental/histogram_encoder.h"

#include "src/algorithms/experimental/random.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

class HistogramEncoderTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_.reset(new RandomNumberGenerator()); }

  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

TEST_F(HistogramEncoderTest, Encode) {
  uint32_t max_index = 10;
  int64_t max_count = 5;
  uint32_t partitions = 5;
  double p = 0.0;
  auto encoder = HistogramEncoder(GetGenerator(), max_index, max_count, partitions, p);

  std::vector<int64_t> histogram = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded = encoder.Encode(histogram, true);
  for (uint32_t index = 0; index <= max_index; index++) {
    std::cout << index << ", true count = " << histogram[index]
              << ", encoded count = " << encoded[index] << std::endl;
  }
}

TEST_F(HistogramEncoderTest, EncodeWithLargeBuckets) {
  uint32_t max_index = 10;
  int64_t max_count = 10;
  uint32_t partitions = 5;
  double p = 0.0;
  auto encoder = HistogramEncoder(GetGenerator(), max_index, max_count, partitions, p);

  std::vector<int64_t> histogram = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded = encoder.Encode(histogram);
  std::vector<uint32_t> encoded_with_rounding = encoder.Encode(histogram, true);
  for (uint32_t index = 0; index <= max_index; index++) {
    std::cout << index << ", true count = " << histogram[index]
              << ", encoded count = " << encoded[index]
              << ", rounded and encoded count = " << encoded_with_rounding[index] << std::endl;
  }
}

TEST_F(HistogramEncoderTest, EstimateSum) {
  uint32_t max_index = 10;
  int64_t max_count = 5;
  uint32_t partitions = 5;
  double p = 0.0;
  auto estimator = HistogramSumEstimator(max_index, max_count, partitions, p);

  std::vector<uint32_t> encoded_histogram_1 = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0};
  std::vector<uint32_t> encoded_histogram_2 = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
  std::vector<uint32_t> encoded_histogram_3 = {4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};

  std::vector<std::vector<uint32_t>> encoded_histograms = {encoded_histogram_1, encoded_histogram_2,
                                                           encoded_histogram_3};

  std::vector<std::pair<double, double>> estimated_sum = estimator.ComputeSum(encoded_histograms);
  for (const auto& item : estimated_sum) {
    std::cout << "Count: " << item.first << ", StdErr: " << item.second << std::endl;
  }
}

}  // namespace cobalt
