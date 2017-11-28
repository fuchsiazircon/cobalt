// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_scheduler.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/report_master/report_master_service.h"
#include "analyzer/store/memory_store.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

using config::ReportRegistry;
using store::DataStore;
using store::MemoryStore;
using store::ReportStore;

namespace {
const char* kReportConfigText = R"(
element {
  customer_id: 1
  project_id: 1
  id: 1
  metric_id: 1
  variable {
    metric_part: "Part1"
  }
}

)";
}  // namespace

class TestingReportStarter : public ReportStarterInterface {
 public:
  virtual ~TestingReportStarter() = default;

  grpc::Status StartReport(const ReportConfig& report_config,
                           uint32_t first_day_index, uint32_t last_day_index,
                           const std::string& export_name,
                           ReportId* report_id_out) override {
    return grpc::Status::OK;
  }
};

class ReportSchedulerTest : public ::testing::Test {
 public:
  void SetUp() {
    auto report_parse_result =
        ReportRegistry::FromString(kReportConfigText, nullptr);
    EXPECT_EQ(config::kOK, report_parse_result.second);
    report_registry_.reset((report_parse_result.first.release()));
    data_store_.reset(new MemoryStore());
    data_store_->DeleteAllRows(DataStore::kReportMetadata);
    report_store_.reset(new ReportStore(data_store_));
    report_starter_.reset(new TestingReportStarter());
    scheduler_.reset(new ReportScheduler(report_registry_, report_store_,
                                         report_starter_.get()));
  }

 protected:
  std::shared_ptr<DataStore> data_store_;
  std::shared_ptr<ReportStore> report_store_;
  std::shared_ptr<ReportRegistry> report_registry_;
  std::unique_ptr<TestingReportStarter> report_starter_;
  std::unique_ptr<ReportScheduler> scheduler_;
};

TEST_F(ReportSchedulerTest, ProcessOneReport) {}

}  // namespace analyzer
}  // namespace cobalt
