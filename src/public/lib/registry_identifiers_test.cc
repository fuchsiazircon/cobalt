// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/public/lib/registry_identifiers.h"

#include <gtest/gtest.h>

namespace cobalt::lib {

TEST(RegistryIdentifiersTest, TriviallyCopyable) {
  EXPECT_TRUE(std::is_trivially_copyable<CustomerIdentifier>::value);
  EXPECT_TRUE(std::is_trivially_copyable<ProjectIdentifier>::value);
}

TEST(RegistryIdentifiersTest, ObjectsAreSmall) {
  EXPECT_LE(sizeof(CustomerIdentifier(2147483647)), 16u);
  EXPECT_LE(sizeof(ProjectIdentifier(CustomerIdentifier(2147483647), 205836624)), 16u);
}

}  // namespace cobalt::lib
