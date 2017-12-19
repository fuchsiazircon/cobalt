// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/googleapis/bigquery_util.h"

#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace util {
namespace googleapis {

// The guts of this test have been commented out so that on our CI and CQ
// bots all we are doing is testing that BigqueryUtil compiles. A developer may
// uncomment the guts of the test and replace the three string tokens:
//
// <cobalt_root_dir>
// <path to some service account key file>
// <put real bucket name here>
//
// appropriately in order to test uploading. Since BigqueryUtil is a very thin
// wrapper around google-api-cpp-client there is almost nothing we could
// mock out for a unit test.
TEST(BigqueryUtilTest, SmokeTest) {
  BigqueryUtil bigquery_util;
  setenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH",
         "/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem", 1);
  setenv("COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS",
         "/home/rudominer/cobalt/src/personal_bt_admin_service_account.json",
         1);
  ASSERT_TRUE(bigquery_util.InitFromDefaultPaths());

  for (size_t i = 0; i < 5; i++) {
    std::string project_id = "fuchsia-cobalt-testing";
    std::string dataset_id = "test_fuchsia_cobalt_reports_1";
    std::string table_id = "foolatency";
    EXPECT_TRUE(bigquery_util.Ping(project_id, dataset_id, table_id));

    std::vector<std::string> column_names = {"Date", "OS", "cpuid", "latency"};
    std::vector<BigqueryRow> rows;
    rows.emplace_back();
    BigqueryRow& row = rows.back();
    row.row_id = "unique_row_id_" + std::to_string(i);
    row.values.emplace_back();
    row.values.back().set_string_value("2017-12-19");
    row.values.emplace_back();
    row.values.back().set_string_value("fuchsia");
    row.values.emplace_back();
    row.values.back().set_string_value("b");
    row.values.emplace_back();
    row.values.back().set_double_value(3.14159);
    EXPECT_TRUE(bigquery_util.InsertRows(project_id, dataset_id, table_id,
                                         column_names, rows));
  }
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
