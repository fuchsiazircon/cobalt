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
  /*
   ASSERT_TRUE(
    gcs_util.Init("/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem",
                  "/home/rudominer/Desktop/"
                  "fuchsia-cobalt-testing-d55ad4adb472.json"));
                  */
  setenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH",
         "/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem", 1);
  setenv("GOOGLE_APPLICATION_CREDENTIALS",
         "/home/rudominer/Desktop/"
         "fuchsia-cobalt-testing-d55ad4adb472.json",
         1);
  ASSERT_TRUE(gcs_util.InitFromDefaultPaths());
  std::string data("Glory glory hallelulyah!");
  ASSERT_TRUE(gcs_util.Ping("fuchsia-cobalt-testing"));
  ASSERT_TRUE(gcs_util.Upload("rudominer-cobalt-test-1", "glory", "text/plain",
                              data.data(), data.size()));
  ASSERT_TRUE(gcs_util.Upload("rudominer-cobalt-test-1", "glory2", "text/plain",
                              data.data(), data.size()));
  ASSERT_TRUE(gcs_util.Ping("fuchsia-cobalt-testing"));
  ASSERT_TRUE(gcs_util.Ping("fuchsia-cobalt-testing"));
}

}  // namespace gcs
}  // namespace util
}  // namespace cobalt
