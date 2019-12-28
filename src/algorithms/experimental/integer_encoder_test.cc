#include "src/algorithms/experimental/integer_encoder.h"

#include "src/algorithms/experimental/random.h"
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

}  // namespace cobalt
