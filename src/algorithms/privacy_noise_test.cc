#include "src/algorithms/privacy_noise.h"

#include "src/algorithms/experimental/random.h"
#include "third_party/googletest/googlemock/include/gmock/gmock.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

using testing::DoubleNear;
using testing::UnorderedElementsAre;
using testing::UnorderedElementsAreArray;

namespace cobalt {
class PrivacyNoiseTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_ = std::make_unique<RandomNumberGenerator>(0); }

  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

TEST_F(PrivacyNoiseTest, RapporPIsZero) {
  std::vector<uint64_t> indices = {2, 3, 5, 8, 10};
  uint64_t max_index = 10;
  double p = 0.0;
  auto noised = ApplyRapporNoise(indices, max_index, p, GetGenerator());
  EXPECT_THAT(noised, UnorderedElementsAreArray(indices));
}

TEST_F(PrivacyNoiseTest, RapporPIsOne) {
  std::vector<uint64_t> indices = {2, 3, 5, 8, 10};
  uint64_t max_index = 10;
  double p = 1.0;
  auto noised = ApplyRapporNoise(indices, max_index, p, GetGenerator());
  EXPECT_THAT(noised, UnorderedElementsAre(0, 1, 4, 6, 7, 9));
}

// Check that the total number of indices changed over 1000 trials is within 3
// standard deviations of the expected number.
TEST_F(PrivacyNoiseTest, NumIndicesChanged) {
  std::vector<uint64_t> indices;
  int num_trials = 1000;
  int total_indices_changed = 0;

  uint64_t max_index = 99;
  double p = 0.1;

  for (int i = 0; i < num_trials; i++) {
    total_indices_changed += ApplyRapporNoise(indices, max_index, p, GetGenerator()).size();
  }

  double stddev = std::sqrt(num_trials * (1 + max_index) * p * (1 - p));
  double interval_radius = 3 * stddev;
  double expected_indices_changed = num_trials * (1 + max_index) * p;
  EXPECT_THAT(static_cast<double>(total_indices_changed),
              DoubleNear(expected_indices_changed, interval_radius));
}

}  // namespace cobalt
