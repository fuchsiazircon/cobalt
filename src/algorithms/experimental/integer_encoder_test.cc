#include "src/algorithms/experimental/integer_encoder.h"

#include "src/algorithms/experimental/random.h"
#include "src/algorithms/experimental/randomized_response.h"
#include "src/registry/buckets_config.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

using config::IntegerBucketConfig;

class IntegerEncoderTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_.reset(new RandomNumberGenerator()); }

  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

  IntegerBuckets MakeIntegerBuckets(int64_t min_int, uint32_t num_buckets, uint32_t step_size) {
    IntegerBuckets buckets;
    auto linear_buckets = buckets.mutable_linear();
    linear_buckets->set_floor(min_int);
    linear_buckets->set_num_buckets(num_buckets);
    linear_buckets->set_step_size(step_size);
    return buckets;
  }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

TEST_F(IntegerEncoderTest, EncodeFromBuckets) {
  int64_t min_int = 0;
  uint32_t partitions = 10;
  uint32_t step_size = 1;
  double p = 0.0;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  auto encoder = IntegerEncoder(GetGenerator(), buckets, p);

  EXPECT_EQ(encoder.Encode(-1), 0u);
  EXPECT_EQ(encoder.Encode(0), 1u);
  EXPECT_EQ(encoder.Encode(1), 2u);
  EXPECT_EQ(encoder.Encode(5), 6u);
  EXPECT_EQ(encoder.Encode(9), 10u);
  EXPECT_EQ(encoder.Encode(10), 11u);
  EXPECT_EQ(encoder.Encode(20), 11u);
}

TEST_F(IntegerEncoderTest, EncodeFromParams) {
  int64_t min_int = 0;
  int64_t max_int = 10;
  uint32_t partitions = 10;
  double p = 0.0;
  auto encoder = IntegerEncoder(GetGenerator(), min_int, max_int, partitions, p);

  EXPECT_EQ(encoder.Encode(-1), 0u);
  EXPECT_EQ(encoder.Encode(0), 1u);
  EXPECT_EQ(encoder.Encode(1), 2u);
  EXPECT_EQ(encoder.Encode(5), 6u);
  EXPECT_EQ(encoder.Encode(9), 10u);
  EXPECT_EQ(encoder.Encode(10), 11u);
  EXPECT_EQ(encoder.Encode(20), 11u);
}

TEST_F(IntegerEncoderTest, EncodeWithRandomRoundingFromBuckets) {
  int64_t min_int = 0;
  uint32_t partitions = 10;
  uint32_t step_size = 1;
  double p = 0.0;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  auto encoder = IntegerEncoder(GetGenerator(), buckets, p);

  EXPECT_EQ(encoder.Encode(-1, true), 0u);
  EXPECT_EQ(encoder.Encode(0, true), 1u);
  EXPECT_EQ(encoder.Encode(1, true), 2u);
  EXPECT_EQ(encoder.Encode(5, true), 6u);
  EXPECT_EQ(encoder.Encode(9, true), 10u);
  EXPECT_EQ(encoder.Encode(10, true), 11u);
  EXPECT_EQ(encoder.Encode(20, true), 11u);
}

TEST_F(IntegerEncoderTest, EncodeWithRandomRoundingFromParams) {
  int64_t min_int = 0;
  int64_t max_int = 10;
  uint32_t partitions = 10;
  double p = 0.0;
  auto encoder = IntegerEncoder(GetGenerator(), min_int, max_int, partitions, p);

  EXPECT_EQ(encoder.Encode(-1, true), 0u);
  EXPECT_EQ(encoder.Encode(0, true), 1u);
  EXPECT_EQ(encoder.Encode(1, true), 2u);
  EXPECT_EQ(encoder.Encode(5, true), 6u);
  EXPECT_EQ(encoder.Encode(9, true), 10u);
  EXPECT_EQ(encoder.Encode(10, true), 11u);
  EXPECT_EQ(encoder.Encode(20, true), 11u);
}

// TODO: use matchers which expect one of two values for the odd indices
TEST_F(IntegerEncoderTest, EncodeWithRandomRoundingFromLargeBuckets) {
  int64_t min_int = 0;
  uint32_t partitions = 10;
  uint32_t step_size = 2;
  double p = 0.0;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  auto encoder = IntegerEncoder(GetGenerator(), buckets, p);

  EXPECT_EQ(encoder.Encode(-1, true), 0u);
  EXPECT_EQ(encoder.Encode(0, true), 1u);
  EXPECT_EQ(encoder.Encode(1, true), 1u);
  EXPECT_EQ(encoder.Encode(2, true), 2u);
  EXPECT_EQ(encoder.Encode(5, true), 3u);
  EXPECT_EQ(encoder.Encode(10, true), 6u);
  EXPECT_EQ(encoder.Encode(21, true), 11u);
}

TEST_F(IntegerEncoderTest, EstimateSumFromBuckets) {
  int64_t min_int = 0;
  uint32_t partitions = 10;
  uint32_t step_size = 1;
  double p = 0.0;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  auto estimator = IntegerSumEstimator(buckets, p);

  std::vector<uint32_t> encoded_vals = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  std::pair<double, double> result = estimator.ComputeSum(encoded_vals);
  EXPECT_EQ(result.first, 45.0);
  EXPECT_EQ(result.second, 0.0);
}

TEST_F(IntegerEncoderTest, EstimateSumFromParams) {
  int64_t min_int = 0;
  int64_t max_int = 10;
  uint32_t partitions = 10;
  double p = 0.0;
  auto estimator = IntegerSumEstimator(min_int, max_int, partitions, p);

  std::vector<uint32_t> encoded_vals = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  std::pair<double, double> result = estimator.ComputeSum(encoded_vals);
  EXPECT_EQ(result.first, 45.0);
  EXPECT_EQ(result.second, 0.0);
}

TEST_F(IntegerEncoderTest, EncodeThenDecode) {
  int64_t min_int = 0;
  int64_t max_int = 10;
  uint32_t partitions = 10;
  double p = 0.05;
  auto encoder = IntegerEncoder(GetGenerator(), min_int, max_int, partitions, p);

  std::vector<uint32_t> true_vals = {1, 1, 2, 3, 4, 5, 5, 5, 6, 4, 2, 1, 0, 8, 7, 6, 5};
  std::vector<uint32_t> encoded_vals;
  for (uint32_t val : true_vals) {
    encoded_vals.push_back(encoder.Encode(val));
  }

  auto estimator = IntegerSumEstimator(min_int, max_int, partitions, p);
  std::pair<double, double> result = estimator.ComputeSum(encoded_vals);
  for (uint32_t i = 0; i < true_vals.size(); i++) {
    std::cout << "True value: " << true_vals[i] << ", encoded value: " << encoded_vals[i]
              << std::endl;
  }
  std::cout << "True total: 65, Estimated total: " << result.first << std::endl;
}

}  // namespace cobalt
