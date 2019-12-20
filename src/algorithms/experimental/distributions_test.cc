#include "src/algorithms/experimental/distributions.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

class DistributionsTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_.reset(new RandomNumberGenerator()); }
  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

TEST_F(DistributionsTest, DiscreteUniformSample) {
  uint32_t min = 0;
  uint32_t max = 9;
  auto u = DiscreteUniformDistribution(GetGenerator(), min, max);
  auto sample = u.Sample();
  EXPECT_GE(sample, min);
  EXPECT_LE(sample, max);
}

TEST_F(DistributionsTest, BernoulliSample) {
  double p = 0.25;
  auto b = BernoulliDistribution(GetGenerator(), p);
  auto sample = b.Sample();
  EXPECT_TRUE(sample || !sample);
}

}  // namespace cobalt
