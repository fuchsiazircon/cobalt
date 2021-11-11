// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/public/lib/registry_identifiers.h"

#include <type_traits>

#include <gtest/gtest.h>

namespace cobalt::lib {

TEST(RegistryIdentifiersTest, IdentifiersAreTriviallyCopyable) {
  EXPECT_TRUE(std::is_trivially_copyable<CustomerIdentifier>::value);
  EXPECT_TRUE(std::is_trivially_copyable<ProjectIdentifier>::value);
  EXPECT_TRUE(std::is_trivially_copyable<MetricIdentifier>::value);
  EXPECT_TRUE(std::is_trivially_copyable<ReportIdentifier>::value);
}

TEST(RegistryIdentifiersTest, IdentifiersAreExpectedSizes) {
  EXPECT_EQ(sizeof(CustomerIdentifier(UINT_MAX)), 4u);
  EXPECT_EQ(sizeof(ProjectIdentifier(CustomerIdentifier(UINT_MAX), UINT_MAX)), 8u);
  EXPECT_EQ(
      sizeof(MetricIdentifier(ProjectIdentifier(CustomerIdentifier(UINT_MAX), UINT_MAX), UINT_MAX)),
      12u);
  EXPECT_EQ(
      sizeof(ReportIdentifier(
          MetricIdentifier(ProjectIdentifier(CustomerIdentifier(UINT_MAX), UINT_MAX), UINT_MAX),
          UINT_MAX)),
      16u);
}

}  // namespace cobalt::lib
