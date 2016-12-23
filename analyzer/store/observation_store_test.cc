// Copyright 2017 The Fuchsia Authors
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

#include "analyzer/store/observation_store.h"

#include <string>

#include "analyzer/store/memory_store.h"
#include "analyzer/store/observation_store_internal.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {
namespace store {

namespace {

static const uint32_t kCustomerId = 1;
static const uint32_t kProjectId = 1;

// Generates a part name with the given index.
std::string PartName(int index) {
  std::string out(15, 0);
  std::snprintf(&out[0], out.size(), "part%.10d", index);
  return out;
}

}  // namespace

// Tests of the internal functions.
namespace internal {

// Tests the functions RowKey() and DayIndexFromRowKey().
TEST(ObservationStoreInteralTest, DayIndexFromRowKey) {
  std::string row_key = RowKey(39, 40, 41, 42, 43, 44);
  EXPECT_EQ(
      "0000000039:0000000040:0000000041:0000000042:00000000000000000043:"
      "0000000044",
      row_key);
  EXPECT_EQ(42, DayIndexFromRowKey(row_key));
}

// Tests the function RangeStartKey
TEST(ObservationStoreInteralTest, RangeStartKey) {
  std::string row_key = RangeStartKey(123, 234, 345, 456);
  EXPECT_EQ(
      "0000000123:0000000234:0000000345:0000000456:00000000000000000000:"
      "0000000000",
      row_key);
}

// Tests the function RangeLimittKey
TEST(ObservationStoreInteralTest, RangeLimitKey) {
  std::string row_key = RangeLimitKey(1234, 2345, 3456, 4567);
  EXPECT_EQ(
      "0000001234:0000002345:0000003456:0000004568:00000000000000000000:"
      "0000000000",
      row_key);

  row_key = RangeLimitKey(1234, 2345, 3456, UINT32_MAX);
  EXPECT_EQ(
      "0000001234:0000002345:0000003456:4294967295:00000000000000000000:"
      "0000000000",
      row_key);
}

// Tests the function GenerateNewRowKey
TEST(ObservationStoreInteralTest, GenerateNewRowKey) {
  std::string row_key = GenerateNewRowKey(12345, 23456, 34567, 45678);
  // Check that row_key has the right length.
  EXPECT_EQ(75, row_key.size());
  // Check that the last two fields are not identically zero.
  EXPECT_NE(
      "0000012345:0000023456:0000034567:0000045678:00000000000000000000:"
      "0000000000",
      row_key);
  // Check all but the last two fields. We don't check the time field or
  // the random field.
  row_key.resize(44);
  EXPECT_EQ("0000012345:0000023456:0000034567:0000045678:", row_key);
}

}  // namespace internal

class ObservationStoreTest : public ::testing::Test {
 protected:
  ObservationStoreTest()
      : mem_store_(new MemoryStore()),
        observation_store_(new ObservationStore(mem_store_)) {
    mem_store_->Clear();
  }

  void AddObservation(uint32_t metric_id, uint32_t day_index, int num_parts) {
    ObservationMetadata metadata;
    metadata.set_customer_id(kCustomerId);
    metadata.set_project_id(kProjectId);
    metadata.set_metric_id(metric_id);
    metadata.set_day_index(day_index);
    Observation observation;
    for (int part_index = 0; part_index < num_parts; part_index++) {
      std::string part_name = PartName(part_index);
      ObservationPart observation_part;
      switch (part_index % 3) {
        case 0:
          observation_part.mutable_forculus()->set_ciphertext(part_name);
          break;
        case 1:
          observation_part.mutable_rappor()->set_data(part_name);
          break;
        default:
          observation_part.mutable_basic_rappor()->set_data(part_name);
          break;
      }
      (*observation.mutable_parts())[part_name].Swap(&observation_part);
    }
    EXPECT_EQ(kOK, observation_store_->AddObservation(metadata, observation));
  }

  void AddObservations(uint32_t metric_id, uint32_t first_day_index,
                       int32_t last_day_index, int num_per_day, int num_parts) {
    for (uint32_t day_index = first_day_index; day_index <= last_day_index;
         day_index++) {
      for (int i = 0; i < num_per_day; i++) {
        AddObservation(metric_id, day_index, num_parts);
      }
    }
  }

  std::shared_ptr<MemoryStore> mem_store_;
  std::unique_ptr<ObservationStore> observation_store_;
};

TEST_F(ObservationStoreTest, Foo) {
  // For metric 1, add 100 observations with 2 parts each for each day in the
  // range [100, 109].
  AddObservations(1, 100, 109, 100, 2);

  // For metric 2, add 200 observations with 1 part each for each day in the
  // range [101, 110].
  AddObservations(1, 101, 110, 200, 1);

  observation_store_->QueryObservations()
}

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
