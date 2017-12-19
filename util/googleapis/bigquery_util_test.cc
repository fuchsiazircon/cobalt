// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <random>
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
  // Used to obtain a seed for the random number engine
  std::random_device rd;
  // Standard mersenne_twister_engine seeded with rd()
  std::mt19937 gen(rd());
  std::chi_squared_distribution<> real_dis(3.0);
  std::uniform_int_distribution<> int_dis(0, 2);
  const std::string os[] = {"linux", "fuchsia"};
  const std::string cpuid[] = {"a", "b", "c"};

  BigqueryUtil bigquery_util;
  setenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH",
         "/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem", 1);
  setenv("COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS",
         "/home/rudominer/cobalt/src/personal_bt_admin_service_account.json",
         1);
  ASSERT_TRUE(bigquery_util.InitFromDefaultPaths());

  std::string project_id = "fuchsia-cobalt-testing";
  std::string dataset_id = "test_fuchsia_cobalt_reports_1";
  std::string base_table_id = "response_latency";
  ASSERT_TRUE(bigquery_util.Ping(project_id, dataset_id, base_table_id));

  std::vector<std::string> column_names = {"OS", "cpuid", "latency"};
  for (int day = 1; day <= 22; day++) {
    std::ostringstream stream;
    stream << base_table_id << "$201712" << std::setfill('0') << std::setw(2)
           << day;
    std::string partition_id = stream.str();
    LOG(INFO) << "Filling partition " << partition_id;
    for (size_t iteration = 0; iteration < 20; iteration++) {
      std::vector<BigqueryRow> rows;
      for (size_t i = 0; i < 10000; i++) {
        rows.emplace_back();
        BigqueryRow& row = rows.back();
        row.values.emplace_back();
        row.values.back().set_string_value(os[int_dis(gen) % 2]);
        row.values.emplace_back();
        row.values.back().set_string_value(cpuid[int_dis(gen)]);
        row.values.emplace_back();
        row.values.back().set_double_value(real_dis(gen) + sqrt(day));
      }
      LOG(INFO) << "Iteration " << iteration << ". Sending " << rows.size()
                << " rows";
      ASSERT_TRUE(bigquery_util
                      .InsertRows(project_id, dataset_id, partition_id,
                                  column_names, rows, 60)
                      .ok());
    }
  }
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
