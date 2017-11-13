// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/gcs/gcs_util.h"

#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace util {
namespace gcs {

TEST(GcUtilTest, Foo) {
  GcsUtil gcs_util;
  ASSERT_TRUE(gcs_util.Init("", ""));
}

}  // namespace gcs
}  // namespace util
}  // namespace cobalt
