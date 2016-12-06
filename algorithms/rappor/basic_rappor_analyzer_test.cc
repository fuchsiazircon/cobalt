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

#include <string>
#include <utility>
#include <vector>

#include "algorithms/rappor/rappor_test_utils.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "util/crypto_util/random_test_utils.h"

namespace cobalt {
namespace rappor {
namespace testing {

namespace {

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

class BasicRapporAnalyzerTest : public ::testing::Test {
 protected:
  void ConstructAnalyzer(int num_categories) {
    num_categories_ = num_categories;
    config_.set_prob_0_becomes_1(prob_0_becomes_1_);
    config_.set_prob_1_stays_1(prob_1_stays_1_);
    config_.clear_string_categories();
    for (int i = 0; i < num_categories; i++) {
      config_.mutable_string_categories()->add_category(CategoryName(i));
    }
    analyzer_.reset(new BasicRapporAnalyzer(config_));
    add_observation_call_count_ = 0;
  }

  void AddObservation(std::string binary_string) {
    EXPECT_TRUE(analyzer_->AddObservation(
        BasicRapporObservationFromString(binary_string)));
    CheckState(++add_observation_call_count_, 0);
  }

  void AddObservations(std::string binary_string, int num_times) {
    for (int count = 0; count < num_times; count++) {
      SCOPED_TRACE(std::string("count=") + std::to_string(count));
      AddObservation(binary_string);
    }
  }

  void CheckState(int expected_num_observations,
                  int expected_observation_errors) {
    EXPECT_EQ(expected_num_observations, analyzer_->num_observations());
    EXPECT_EQ(expected_observation_errors, analyzer_->observation_errors());
  }

  void ExpectRawCounts(std::vector<size_t> expected_counts) {
    EXPECT_EQ(expected_counts, analyzer_->raw_category_counts());
  }

  void AnalyzeAndCheckOnePosition(int position, double expected_estimate,
                                  double expected_std_err) {
    auto results = analyzer_->Analyze();
    EXPECT_FLOAT_EQ(expected_estimate, results[position].count_estimate);
    EXPECT_FLOAT_EQ(expected_std_err, results[position].std_error);
  }

  // Performs basic RAPPOR, but focuses on only a single bit.
  //
  // We use Basic RAPPOR with 24 bits but each time the test runs we single out
  // one |bit_index| to use. Only that |bit_index| receives any non-zero
  // observation data and only that |bit_index| is validated.
  //
  // Uses the currently set values for prob_0_becomes_1_ and prob_1_stays_1_.
  // There will be |n| total observations with |y| 1's and |n-y| 0's.
  void DoOneBitTest(int n, int y, double expected_estimate,
                    double expected_std_err) {
    // We pick six different bits out of the 24 bits to test.
    for (int bit_index : {0, 1, 7, 8, 15, 23}) {
      SCOPED_TRACE(std::to_string(n) + ", " + std::to_string(y));
      // Construct an analyzer for 24 bit Basic RAPPOR.
      ConstructAnalyzer(24);
      // Add y observations with a 1 in position bit_index.
      AddObservations(BuildBitPatternString(24, bit_index, '1', '0'), y);
      // Add n-y observations with a 0 in position bit_index.
      AddObservations(BuildBitPatternString(24, bit_index, '0', '0'), n - y);
      // Analyze and check position bit_index
      AnalyzeAndCheckOnePosition(bit_index, expected_estimate,
                                 expected_std_err);
    }
  }

  // The value of num_categories_ is set in ConstructAnalyzer().
  int num_categories_ = 0;
  // By default this test uses no randomization. Individual tests may override
  // this.
  float prob_0_becomes_1_ = 0.0;
  float prob_1_stays_1_ = 1.0;
  BasicRapporConfig config_;
  std::unique_ptr<BasicRapporAnalyzer> analyzer_;
  int add_observation_call_count_ = 0;
};

// Tests the raw counts when there are three categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsThreeCategories) {
  // Construct an analyzer for BasicRappor with three categories.
  ConstructAnalyzer(3);

  AddObservation("00000000");
  ExpectRawCounts({0, 0, 0});

  AddObservation("00000000");
  ExpectRawCounts({0, 0, 0});

  AddObservation("00000001");
  ExpectRawCounts({1, 0, 0});

  AddObservation("00000001");
  ExpectRawCounts({2, 0, 0});

  AddObservation("00000010");
  ExpectRawCounts({2, 1, 0});

  AddObservation("00000010");
  ExpectRawCounts({2, 2, 0});

  AddObservation("00000011");
  ExpectRawCounts({3, 3, 0});

  AddObservation("00000100");
  ExpectRawCounts({3, 3, 1});

  AddObservation("00000101");
  ExpectRawCounts({4, 3, 2});

  AddObservation("00000011");
  ExpectRawCounts({5, 4, 2});

  AddObservation("00000111");
  ExpectRawCounts({6, 5, 3});

  AddObservation("00000111");
  ExpectRawCounts({7, 6, 4});

  for (int i = 0; i < 1000; i++) {
    AddObservation("00000101");
  }
  ExpectRawCounts({1007, 6, 1004});

  // The extra high-order-bits should be ignored
  AddObservation("11111000");
  ExpectRawCounts({1007, 6, 1004});
}

// Tests the raw counts when there are ten categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsTenCategories) {
  // Construct an analyzer for BasicRappor with 10 categories.
  ConstructAnalyzer(10);

  AddObservation("0000000000000000");
  ExpectRawCounts({0, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000000");
  ExpectRawCounts({0, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000001");
  ExpectRawCounts({1, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000001");
  ExpectRawCounts({2, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000010");
  ExpectRawCounts({2, 1, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000010");
  ExpectRawCounts({2, 2, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000011");
  ExpectRawCounts({3, 3, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000100");
  ExpectRawCounts({3, 3, 1, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000101");
  ExpectRawCounts({4, 3, 2, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000011");
  ExpectRawCounts({5, 4, 2, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000111");
  ExpectRawCounts({6, 5, 3, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000111");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000001000000000");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 0, 0, 1});

  AddObservation("0000000100000000");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 0, 1, 1});

  AddObservation("0000000010000000");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 1, 1, 1});

  AddObservation("0000001010000000");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 2, 1, 2});

  AddObservation("0000001110000000");
  ExpectRawCounts({7, 6, 4, 0, 0, 0, 0, 3, 2, 3});

  for (int i = 0; i < 1000; i++) {
    AddObservation("0000000100000101");
  }
  ExpectRawCounts({1007, 6, 1004, 0, 0, 0, 0, 3, 1002, 3});

  // The extra high-order-bits should be ignored
  AddObservation("1111110000000000");
  ExpectRawCounts({1007, 6, 1004, 0, 0, 0, 0, 3, 1002, 3});
}

// Tests the raw counts when there are 1,000 categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsThousandCategories) {
  // Construct an analyzer for BasicRappor with 1000 categories.
  ConstructAnalyzer(1000);
  // Iterate 100 times
  for (int iteration = 0; iteration < 100; iteration++) {
    // For i = 0, 10, 20, 30, .....
    for (int bit_index = 0; bit_index < 1000; bit_index += 10) {
      // Add an observation with category i alone set.
      AddObservation(BuildBitPatternString(1000, bit_index, '1', '0'));
    }
  }

  // Check the counts.
  for (int category = 0; category < 1000; category++) {
    size_t expected_count = (category % 10 == 0 ? 100 : 0);
    EXPECT_EQ(expected_count, analyzer_->raw_category_counts()[category]);
  }
}

// Tests various combinations of Basic RAPPOR by invoking DoOnebitTest().
TEST_F(BasicRapporAnalyzerTest, OneBitTest) {
  {
    SCOPED_TRACE("p=0 q=1 n=100 y=0");
    int n = 100;
    int y = 0;
    double expected_estimate = 0;
    double expected_std_err = 0;
    DoOneBitTest(n, y, expected_estimate, expected_std_err);
  }
  {
    SCOPED_TRACE("p=0 q=1 n=100 y=0");
    int n = 100;
    int y = 1;
    double expected_estimate = 1;
    double expected_std_err = 0;
    DoOneBitTest(n, y, expected_estimate, expected_std_err);
  }
  {
    SCOPED_TRACE("p=0 q=1 n=100 y=99");
    int n = 100;
    int y = 99;
    double expected_estimate = 99;
    double expected_std_err = 0;
    DoOneBitTest(n, y, expected_estimate, expected_std_err);
  }
}

}  // namespace testing
}  // namespace rappor
}  // namespace cobalt
