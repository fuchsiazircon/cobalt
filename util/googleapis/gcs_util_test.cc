// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/crypto_util/random.h"
#include "util/googleapis/gcs_util.h"

#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace util {
namespace googleapis {

// The guts of this test have been commented out so that on our CI and CQ
// bots all we are doing is testing that GcsUtil compiles. A developer may
// uncomment the guts of the test and replace the three string tokens:
//
// <cobalt_root_dir>
// <path to some service account key file>
// <put real bucket name here>
//
// appropriately in order to test uploading. Since GcsUtil is a very thin
// wrapper around google-api-cpp-client there is almost nothing we could
// mock out for a unit test.
TEST(GcsUtilTest, SmokeTest) {
  GcsUtil gcs_util;
  setenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH",
         "/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem", 1);
  setenv("COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS",
         "/home/rudominer/cobalt/src/personal_bt_admin_service_account.json",
         1);
  std::string bucket_name = "rudominer-cobalt-test-1";
  ASSERT_TRUE(gcs_util.InitFromDefaultPaths());
  ASSERT_TRUE(gcs_util.Ping(bucket_name));
  std::string data(1024, 'x');
  crypto::Random random;
  for (int i = 0; i < 20; i++) {
    data.resize(data.size() * 2);
    random.RandomString(&data);
    std::string file_name = "big_file_" + std::to_string(data.size());
    LOG(INFO) << "Attempting to upload a file of size " << data.size();
    ASSERT_TRUE(gcs_util
                    .Upload(bucket_name, file_name, "application/octet-stream",
                            data.data(), data.size(), 120)
                    .ok());
    LOG(INFO) << "Successfully uploaded a file of size " << data.size();
  }
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
