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

using config::AnalyzerConfig;
using store::DataStore;
using store::MemoryStore;
using store::ReportStore;

class ReportSchedulerTest : public ::testing::Test {
 public:
  void SetUp() {
    data_store_.reset(new MemoryStore());
    data_store_->DeleteAllRows(DataStore::kReportMetadata);
    report_store_.reset(new ReportStore(data_store_));
    service_.reset(new ReportMasterService(
        0, observation_store_, report_store_, config_,
        grpc::InsecureServerCredentials(), auth_enforcer, nullptr));
    scheduler_.rest(new ReportScheduler(config_, report_store_, service.get()));
  }

 protected:
  std::shared_ptr<DataStore> data_store_;
  std::shared_ptr<ReportStore> report_store_;
  std::shared_ptr<AnalyzerConfig> config_;
  std::unique_ptr<ReportMasterService> service_;
  std::unique_ptr<ReportScheduler> scheduler_;
};

TEST_F(ReportSchedulerTest, ProcessOneReport) {}

}  // namespace analyzer
}  // namespace cobalt
