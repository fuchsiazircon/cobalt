#include "src/algorithms/privacy/randomized_round.h"

#include "src/algorithms/random/random.h"
#include "third_party/googletest/googlemock/include/gmock/gmock.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

using ::testing::AnyOf;
using ::testing::Eq;

namespace cobalt {

TEST(DoubleToIndexTest, EqualsIndexPoint) {
  double min_value = -4.0;
  double max_value = 6.0;
  uint64_t num_index_points = 6;
  double value = -2.0;
  uint64_t expected_index = 1u;
  RandomNumberGenerator gen;

  EXPECT_EQ(expected_index,
            DoubleToIndex(value, min_value, max_value, num_index_points, &gen));
}

TEST(DoubleToIndexTest, EqualsMaxValue) {
  double min_value = -4.0;
  double max_value = 6.0;
  uint64_t num_index_points = 6;
  double value = 6.0;
  uint64_t expected_index = 5u;
  RandomNumberGenerator gen;

  EXPECT_EQ(expected_index,
            DoubleToIndex(value, min_value, max_value, num_index_points, &gen));
}

TEST(DoubleToIndexTest, EqualsMinValue) {
  double min_value = -4.0;
  double max_value = 6.0;
  uint64_t num_index_points = 6;
  double value = -4.0;
  uint64_t expected_index = 0u;
  RandomNumberGenerator gen;

  EXPECT_EQ(expected_index,
            DoubleToIndex(value, min_value, max_value, num_index_points, &gen));
}

TEST(DoubleToIndexTest, InBetweenTwoIndicesNoSeed) {
  double min_value = -4.0;
  double max_value = 6.0;
  uint64_t num_index_points = 6;
  double value = -1.0;
  uint64_t lower_index = 1u;
  uint64_t upper_index = 2u;
  RandomNumberGenerator gen;

  for (int i = 0; i < 1000; i++) {
    EXPECT_THAT(
        DoubleToIndex(value, min_value, max_value, num_index_points, &gen),
        AnyOf(Eq(lower_index), Eq(upper_index)));
  }
}

}  // namespace cobalt
