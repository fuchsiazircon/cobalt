#include "src/algorithms/experimental/randomized_response.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

class ResponseRandomizerTest : public ::testing::Test {
 protected:
  void SetUp() override { gen_.reset(new RandomNumberGenerator()); }
  RandomNumberGenerator* GetGenerator() { return gen_.get(); }

 private:
  std::unique_ptr<RandomNumberGenerator> gen_;
};

// Encode each index from 0 to 999 inclusive and count how many indices differ from their
// encoding. Fail if a Z-test at level 0.05 rejects the hypothesis that Pr[i =
// randomizer.Encode(i)] is equal to 0.2475.
TEST_F(ResponseRandomizerTest, Encode) {
  uint32_t max_index = 999;
  double p = 0.25;
  auto randomizer = ResponseRandomizer(GetGenerator(), max_index, p);
  std::vector<uint32_t> encoded_indices;
  for (uint32_t i = 0; i <= max_index; i++) {
    encoded_indices.push_back(randomizer.Encode(i));
  }
  int diff = 0;
  for (uint32_t i = 0; i < max_index; i++) {
    if (i != encoded_indices[i]) {
      ++diff;
    }
  }
  EXPECT_GE(diff, 222);
  EXPECT_LE(diff, 275);
}

}  // namespace cobalt
