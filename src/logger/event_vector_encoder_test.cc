// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/event_vector_encoder.h"

#include "src/registry/metric_definition.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::logger {

namespace {
std::string EventVectorStr(const std::vector<uint32_t> &event_vector) {
  std::stringstream buf;
  buf << "{";
  for (uint32_t event_code : event_vector) {
    buf << event_code << ", ";
  }
  buf << "}";
  return buf.str();
}
}  // namespace

TEST(GetNumEventCodesTest, ConsecutiveNoMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[0] = "dim_0";
  (*dimension.mutable_event_codes())[1] = "dim_1";
  (*dimension.mutable_event_codes())[2] = "dim_2";

  EXPECT_EQ(GetNumEventCodes(dimension), 3u);
}

TEST(GetNumEventCodesTest, NotConsecutiveNoMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[0] = "dim_0";
  (*dimension.mutable_event_codes())[100] = "dim_1";
  (*dimension.mutable_event_codes())[200] = "dim_2";

  EXPECT_EQ(GetNumEventCodes(dimension), 3u);
}

TEST(GetNumEventCodesTest, MaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  dimension.set_max_event_code(10);
  (*dimension.mutable_event_codes())[1] = "dim_0";
  (*dimension.mutable_event_codes())[2] = "dim_1";

  EXPECT_EQ(GetNumEventCodes(dimension), 11u);
}

TEST(EncodeEventCodeForDimensionTest, ConsecutiveNoMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[0] = "dim_0";
  (*dimension.mutable_event_codes())[1] = "dim_1";
  (*dimension.mutable_event_codes())[2] = "dim_2";

  uint32_t event_code = 1;
  uint64_t encoded_event_code = 1u;
  auto status_or_encoded = EncodeEventCodeForDimension(event_code, dimension);
  ASSERT_TRUE(status_or_encoded.ok());
  EXPECT_EQ(status_or_encoded.ValueOrDie(), encoded_event_code);

  auto status_or_decoded = DecodeEventCodeForDimension(encoded_event_code, dimension);
  ASSERT_TRUE(status_or_decoded.ok());
  EXPECT_EQ(status_or_decoded.ValueOrDie(), event_code);
}

TEST(EncodeEventCodeForDimensionTest, NotConsecutiveNoMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[0] = "dim_0";
  (*dimension.mutable_event_codes())[100] = "dim_1";
  (*dimension.mutable_event_codes())[200] = "dim_2";

  uint32_t event_code = 100;
  uint64_t encoded_event_code = 1u;
  auto status_or_encoded = EncodeEventCodeForDimension(event_code, dimension);
  ASSERT_TRUE(status_or_encoded.ok());
  EXPECT_EQ(status_or_encoded.ValueOrDie(), encoded_event_code);

  auto status_or_decoded = DecodeEventCodeForDimension(encoded_event_code, dimension);
  ASSERT_TRUE(status_or_decoded.ok());
  EXPECT_EQ(status_or_decoded.ValueOrDie(), event_code);
}

TEST(EncodeEventCodeForDimensionTest, MaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  dimension.set_max_event_code(10);
  (*dimension.mutable_event_codes())[1] = "dim_0";
  (*dimension.mutable_event_codes())[2] = "dim_1";

  uint32_t event_code = 8;
  uint64_t encoded_event_code = 8u;
  auto status_or_encoded = EncodeEventCodeForDimension(event_code, dimension);
  ASSERT_TRUE(status_or_encoded.ok());
  EXPECT_EQ(status_or_encoded.ValueOrDie(), encoded_event_code);

  auto status_or_decoded = DecodeEventCodeForDimension(encoded_event_code, dimension);
  ASSERT_TRUE(status_or_decoded.ok());
  EXPECT_EQ(status_or_decoded.ValueOrDie(), event_code);
}

TEST(EncodeEventCodeForDimensionTest, EventCodeLargerThanMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  dimension.set_max_event_code(10);
  (*dimension.mutable_event_codes())[1] = "dim_0";
  (*dimension.mutable_event_codes())[2] = "dim_1";

  uint32_t event_code = 20;
  auto status_or_encoded = EncodeEventCodeForDimension(event_code, dimension);
  ASSERT_FALSE(status_or_encoded.ok());
}

TEST(EncodeEventCodeForDimensionTest, InvalidEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[1] = "dim_0";
  (*dimension.mutable_event_codes())[3] = "dim_1";

  uint32_t event_code = 2;
  auto status_or_encoded = EncodeEventCodeForDimension(event_code, dimension);
  ASSERT_FALSE(status_or_encoded.ok());
}

TEST(DecodeEventCodeForDimensionTest, InvalidEncodedEventCodeNoMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  (*dimension.mutable_event_codes())[1] = "dim_0";
  (*dimension.mutable_event_codes())[3] = "dim_1";

  uint64_t encoded_event_code = 10;
  auto status_or_decoded = DecodeEventCodeForDimension(encoded_event_code, dimension);
  ASSERT_FALSE(status_or_decoded.ok());
}

TEST(DecodeEventCodeForDimensionTest, InvalidEncodedEventCodeMaxEventCode) {
  MetricDefinition::MetricDimension dimension;
  dimension.set_dimension("dimension 1");
  dimension.set_max_event_code(10);

  uint64_t encoded_event_code = 20;
  auto status_or_decoded = DecodeEventCodeForDimension(encoded_event_code, dimension);
  ASSERT_FALSE(status_or_decoded.ok());
}

TEST(EncodeEventVectorTest, WorksWithValidEventCodes) {
  MetricDefinition metric_def;
  auto dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[1] = "dim_1";
  (*dimension->mutable_event_codes())[2] = "dim_2";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_non_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[100] = "dim_1";
  (*dimension->mutable_event_codes())[200] = "dim_2";
  (*dimension->mutable_event_codes())[300] = "dim_3";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_max_event_code");
  dimension->set_max_event_code(10);
  (*dimension->mutable_event_codes())[1] = "dim_0";
  (*dimension->mutable_event_codes())[2] = "dim_1";

  std::vector<uint32_t> event_vector = {0, 0, 0};
  std::vector<uint32_t> non_consecutive_dim = {0, 100, 200, 300};
  uint64_t expected = 0;
  for (event_vector[2] = 0;
       event_vector[2] < uint32_t(metric_def.metric_dimensions(2).event_codes_size());
       ++event_vector[2]) {
    for (uint32_t event_code_1 : non_consecutive_dim) {
      event_vector[1] = event_code_1;
      for (event_vector[0] = 0;
           event_vector[0] < uint32_t(metric_def.metric_dimensions(0).event_codes_size());
           event_vector[0]++) {
        auto status_or_encoded_event_vector = EncodeEventVector(event_vector, metric_def);
        ASSERT_TRUE(status_or_encoded_event_vector.ok());

        uint64_t encoded_event_vector = status_or_encoded_event_vector.ValueOrDie();
        EXPECT_EQ(encoded_event_vector, expected) << EventVectorStr(event_vector);

        auto status_or_decoded_event_vector = DecodeEventVector(encoded_event_vector, metric_def);
        ASSERT_TRUE(status_or_decoded_event_vector.ok());
        EXPECT_EQ(status_or_decoded_event_vector.ValueOrDie(), event_vector);
        expected++;
      }
    }
  }
}

TEST(EncodeEventVectorTest, WrongEventVectorSize) {
  MetricDefinition metric_def;
  auto dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[1] = "dim_1";
  (*dimension->mutable_event_codes())[2] = "dim_2";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_non_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[100] = "dim_1";
  (*dimension->mutable_event_codes())[200] = "dim_2";
  (*dimension->mutable_event_codes())[300] = "dim_3";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_max_event_code");
  dimension->set_max_event_code(10);
  (*dimension->mutable_event_codes())[1] = "dim_0";
  (*dimension->mutable_event_codes())[2] = "dim_1";

  std::vector<uint32_t> event_vector = {2, 3};
  EXPECT_FALSE(EncodeEventVector(event_vector, metric_def).ok());
}

TEST(EncodeEventVectorTest, InvalidEncodedEventVector) {
  MetricDefinition metric_def;
  auto dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[1] = "dim_1";
  (*dimension->mutable_event_codes())[2] = "dim_2";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_non_consecutive");
  (*dimension->mutable_event_codes())[0] = "dim_0";
  (*dimension->mutable_event_codes())[100] = "dim_1";
  (*dimension->mutable_event_codes())[200] = "dim_2";
  (*dimension->mutable_event_codes())[300] = "dim_3";

  dimension = metric_def.add_metric_dimensions();
  dimension->set_dimension("dimension_max_event_code");
  dimension->set_max_event_code(10);
  (*dimension->mutable_event_codes())[1] = "dim_0";
  (*dimension->mutable_event_codes())[2] = "dim_1";

  // There are 132 distinct event vectors. So, 134 cannot refer to an event vector.
  uint64_t invalid_encoded_event_vector = 134;
  EXPECT_FALSE(DecodeEventVector(invalid_encoded_event_vector, metric_def).ok());
}

}  // namespace cobalt::logger
