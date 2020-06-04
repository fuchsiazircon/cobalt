// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/event_vector_encoder.h"

#include "src/registry/metric_definition.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::logger {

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

}  // namespace cobalt::logger
