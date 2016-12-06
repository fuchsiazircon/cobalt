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
  void ConstructAnalyzer(int num_categories, double p, double q) {
    num_categories_ = num_categories;
    config_.set_prob_0_becomes_1(p);
    config_.set_prob_1_stays_1(q);
    config_.clear_string_categories();
    for (int i = 0; i < num_categories; i++) {
      config_.mutable_string_categories()->add_category(CategoryName(i));
    }
    analyzer_.reset(new BasicRapporAnalyzer(config_));
  }

  void AddObservation(std::string binary_string) {
    EXPECT_TRUE(analyzer_->AddObservation(
        BasicRapporObservationFromString(binary_string)));
    CheckState(++add_observation_call_count_, 0);
  }

  void CheckState(int expected_num_observations,
                  int expected_observation_errors) {
    EXPECT_EQ(expected_num_observations, analyzer_->num_observations());
    EXPECT_EQ(expected_observation_errors, analyzer_->observation_errors());
  }

  void ExpectCounts(std::vector<size_t> expected_counts) {
    EXPECT_EQ(expected_counts, analyzer_->raw_category_counts());
  }

  void AnalyzeAndCheck(std::vector<double> expected_counts) {
    auto results = analyzer_->Analyze();
    EXPECT_EQ(num_categories_, results.size());
    EXPECT_EQ(num_categories_, expected_counts.size());
    for (int i = 0; i < expected_counts.size(); i++) {
      EXPECT_EQ(expected_counts[i], results[i].count_estimate) << "i=" << i;
    }
  }

  int num_categories_ = 0;
  BasicRapporConfig config_;
  std::unique_ptr<BasicRapporAnalyzer> analyzer_;
  int add_observation_call_count_ = 0;
};

// Tests the raw counts when there are three categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsThreeCategories) {
  // Construct an analyzer for BasicRappor with three categories.
  ConstructAnalyzer(3, 0.3, 0.7);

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

  for (int i = 0; i < 1000; i++) {
    AddObservation("00000101");
  }
  ExpectCounts({1007, 6, 1004});

  // The extra high-order-bits should be ignored
  AddObservation("11111000");
  ExpectCounts({1007, 6, 1004});
}

// Tests the raw counts when there are ten categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsTenCategories) {
  // Construct an analyzer for BasicRappor with 10 categories.
  ConstructAnalyzer(10, 0.3, 0.7);

  AddObservation("0000000000000000");
  ExpectCounts({0, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000000");
  ExpectCounts({0, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000001");
  ExpectCounts({1, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000001");
  ExpectCounts({2, 0, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000010");
  ExpectCounts({2, 1, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000010");
  ExpectCounts({2, 2, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000011");
  ExpectCounts({3, 3, 0, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000100");
  ExpectCounts({3, 3, 1, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000101");
  ExpectCounts({4, 3, 2, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000011");
  ExpectCounts({5, 4, 2, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000111");
  ExpectCounts({6, 5, 3, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000000000000111");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 0, 0, 0});

  AddObservation("0000001000000000");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 0, 0, 1});

  AddObservation("0000000100000000");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 0, 1, 1});

  AddObservation("0000000010000000");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 1, 1, 1});

  AddObservation("0000001010000000");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 2, 1, 2});

  AddObservation("0000001110000000");
  ExpectCounts({7, 6, 4, 0, 0, 0, 0, 3, 2, 3});

  for (int i = 0; i < 1000; i++) {
    AddObservation("0000000100000101");
  }
  ExpectCounts({1007, 6, 1004, 0, 0, 0, 0, 3, 1002, 3});

  // The extra high-order-bits should be ignored
  AddObservation("1111110000000000");
  ExpectCounts({1007, 6, 1004, 0, 0, 0, 0, 3, 1002, 3});
}

// Tests the raw counts when there are 1,000 categories.
TEST_F(BasicRapporAnalyzerTest, RawCountsThousandCategories) {
  // Construct an analyzer for BasicRappor with 1000 categories.
  ConstructAnalyzer(1000, 0.3, 0.7);
  // Iterate 100 times
  for (int iteration = 0; iteration < 100; iteration++) {
    // For i = 0, 10, 20, 30, .....
    for (int bit_index = 0; bit_index < 1000; bit_index += 10) {
      // Add an observation with category i alone set.
      AddObservation(BuildBitPatternString(1000, bit_index, '1', '0'));
    }
  }

  // Check the counts.
  for (int bit_index = 0; bit_index < 1000; bit_index++) {
    size_t expected_count = (bit_index % 10 == 0 ? 100 : 0);
    EXPECT_EQ(expected_count, analyzer_->raw_category_counts()[bit_index]);
  }
}

// We test the Analyze() function in the case where there are two
// categories and we add observations that contain a 1 for category 1
// but a zero for category 2.
TEST_F(BasicRapporAnalyzerTest, AnalyzeTwoCategories) {
  {
    // When no observations are added the expected count should be zero.
    SCOPED_TRACE("");
    ConstructAnalyzer(2, 0.3, 0.7);
    AnalyzeAndCheck({0, 0});
  }

  {
    // One obseration added.
    SCOPED_TRACE("");
    ConstructAnalyzer(2, 0.5, 0.500001);
    AddObservation("00000001");
    AnalyzeAndCheck({1, 0});
  }
}

}  // namespace testing
}  // namespace rappor
}  // namespace cobalt
