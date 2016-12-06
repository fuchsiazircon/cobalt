// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include "algorithms/rappor/basic_rappor_analyzer.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "util/crypto_util/random_test_utils.h"

namespace cobalt {
namespace rappor {

namespace {

// Given a string of "0"s and "1"s of length a multiple of 8, returns
// the bytes whose binary representation is given by the string.
std::string BinaryStringToData(const std::string& binary_string) {
  size_t num_bits = binary_string.size();
  EXPECT_EQ(0, num_bits % 8);
  size_t num_bytes = num_bits / 8;
  std::string result(num_bytes, char(0));
  size_t byte_index = 0;
  uint8_t bit_mask = 1 << 7;
  for (char c : binary_string) {
    if (c == '1') {
      result[byte_index] |= bit_mask;
    }
    bit_mask >>= 1;
    if (bit_mask == 0) {
      byte_index++;
      bit_mask = 1 << 7;
    }
  }
  return result;
}

// Given a string of "0"s and "1"s of length a multiple of 8, returns
// a BasicRapporObservation whose data is equal to the bytes whose binary
// representation is given by the string.
BasicRapporObservation BasicRapporObservationFromString(
    const std::string& binary_string) {
  BasicRapporObservation obs;
  obs.set_data(std::move(BinaryStringToData(binary_string)));
  return obs;
}

}  // namespace

// Test the function BinaryStringToData
TEST(UtilityTest, BinaryStringToData) {
  // One byte
  EXPECT_EQ(std::string("\0", 1), BinaryStringToData("00000000"));
  EXPECT_EQ(std::string("\1", 1), BinaryStringToData("00000001"));
  EXPECT_EQ(std::string("\x2", 1), BinaryStringToData("00000010"));
  EXPECT_EQ(std::string("\x3", 1), BinaryStringToData("00000011"));
  EXPECT_EQ(std::string("\xFE", 1), BinaryStringToData("11111110"));

  // Two bytes
  EXPECT_EQ(std::string("\0\0", 2), BinaryStringToData("0000000000000000"));
  EXPECT_EQ(std::string("\0\1", 2), BinaryStringToData("0000000000000001"));
  EXPECT_EQ(std::string("\1\0", 2), BinaryStringToData("0000000100000000"));
  EXPECT_EQ(std::string("\1\xFE", 2), BinaryStringToData("0000000111111110"));

  // Three bytes
  EXPECT_EQ(std::string("\0\0\0", 3),
            BinaryStringToData("000000000000000000000000"));
  EXPECT_EQ(std::string("\0\0\1", 3),
            BinaryStringToData("000000000000000000000001"));
  EXPECT_EQ(std::string("\0\1\0", 3),
            BinaryStringToData("000000000000000100000000"));
  EXPECT_EQ(std::string("\1\1\0", 3),
            BinaryStringToData("000000010000000100000000"));
}

class BasicRapporAnalyzerTest : public ::testing::Test {
 protected:
  virtual void SetUp() {
    config_.set_prob_0_becomes_1(0.3);
    config_.set_prob_1_stays_1(0.7);
    config_.mutable_string_categories()->add_category("dog");
    config_.mutable_string_categories()->add_category("cat");
    config_.mutable_string_categories()->add_category("fish");
    ConstructAnalyzer();
  }

  void ConstructAnalyzer() {
    analyzer_.reset(new BasicRapporAnalyzer(config_));
  }

  void AddObservation(std::string binary_string) {
    static int expected_num_observations = 0;
    EXPECT_TRUE(analyzer_->AddObservation(
        BasicRapporObservationFromString(binary_string)));
    CheckState(++expected_num_observations, 0);
  }

  void CheckState(int expected_num_observations,
                  int expected_observation_errors) {
    EXPECT_EQ(expected_num_observations, analyzer_->num_observations());
    EXPECT_EQ(expected_observation_errors, analyzer_->observation_errors());
  }

  void ExpectCounts(std::vector<size_t> expected_counts) {
     EXPECT_EQ(expected_counts, analyzer_->raw_category_counts());
  }

  BasicRapporConfig config_;
  std::unique_ptr<BasicRapporAnalyzer> analyzer_;
};

TEST_F(BasicRapporAnalyzerTest, TestAddObservation) {
  AddObservation("00000000");
  ExpectCounts({0, 0, 0});

  AddObservation("00000000");
  ExpectCounts({0, 0, 0});

  AddObservation("00000001");
  ExpectCounts({1, 0, 0});

  AddObservation("00000001");
  ExpectCounts({2, 0, 0});

  AddObservation("00000010");
  ExpectCounts({2, 1, 0});

  AddObservation("00000010");
  ExpectCounts({2, 2, 0});

  AddObservation("00000011");
  ExpectCounts({3, 3, 0});

  AddObservation("00000100");
  ExpectCounts({3, 3, 1});

  AddObservation("00000101");
  ExpectCounts({4, 3, 2});

  AddObservation("00000011");
  ExpectCounts({5, 4, 2});

  AddObservation("00000111");
  ExpectCounts({6, 5, 3});

  AddObservation("00000111");
  ExpectCounts({7, 6, 4});
}

}  // namespace rappor
}  // namespace cobalt
