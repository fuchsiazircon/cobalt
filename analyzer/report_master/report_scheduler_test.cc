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
#include "util/datetime_util.h"

namespace cobalt {
namespace analyzer {

using config::ReportRegistry;
using store::DataStore;
using store::MemoryStore;
using store::ReportStore;
using util::IncrementingClock;

namespace {
const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;
const uint32_t kCurrentDayIndex = 12345;
const uint32_t kStartingTimeSeconds =
    kCurrentDayIndex * util::kNumUnixSecondsPerDay;

const char* kReportConfigText = R"(
element {
  customer_id: 1
  project_id: 1
  id: 1
  metric_id: 1
  variable {
    metric_part: "Part1"
  }
  report_type: HISTOGRAM
  report_delay_days: 3
  aggregation_epoch_type: DAY
}

)";
}  // namespace

class FakeReportStarter : public ReportStarterInterface {
 public:
  FakeReportStarter(std::shared_ptr<ReportStore> report_store)
      : report_store_(report_store) {}
  virtual ~FakeReportStarter() = default;

  grpc::Status StartReport(const ReportConfig& report_config,
                           uint32_t first_day_index, uint32_t last_day_index,
                           const std::string& export_name,
                           ReportId* report_id_out) override {
    report_id_out->Clear();
    report_id_out->set_customer_id(kCustomerId);
    report_id_out->set_project_id(kProjectId);
    report_id_out->set_report_config_id(report_config.id());
    auto store_status = report_store_->StartNewReport(
        first_day_index, last_day_index, false, export_name,
        report_config.report_type(), {0}, report_id_out);
    EXPECT_EQ(store::kOK, store_status);
    started_report_ids_.push_back(*report_id_out);
    first_day_indices_.push_back(first_day_index);
    last_day_indices_.push_back(last_day_index);
    export_names_.push_back(export_name);
    return grpc::Status::OK;
  }

  std::vector<ReportId> TakeStartedReportIds() {
    auto temp = std::move(started_report_ids_);
    started_report_ids_.clear();
    return temp;
  }

  std::vector<uint32_t> TakeFirstDayIndices() {
    auto temp = std::move(first_day_indices_);
    first_day_indices_.clear();
    return temp;
  }

  std::vector<uint32_t> TakeLastDayIndices() {
    auto temp = std::move(last_day_indices_);
    last_day_indices_.clear();
    return temp;
  }

  std::vector<std::string> TakeExportNames() {
    auto temp = std::move(export_names_);
    export_names_.clear();
    return temp;
  }

 private:
  std::vector<ReportId> started_report_ids_;
  std::vector<uint32_t> first_day_indices_;
  std::vector<uint32_t> last_day_indices_;
  std::vector<std::string> export_names_;
  std::shared_ptr<ReportStore> report_store_;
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
    report_starter_.reset(new FakeReportStarter(report_store_));
    scheduler_.reset(new ReportScheduler(report_registry_, report_store_,
                                         report_starter_.get()));
    clock_.reset(new IncrementingClock());
    clock_->set_time(util::FromUnixSeconds(kStartingTimeSeconds));
    clock_->set_increment(std::chrono::seconds(1));
    scheduler_->clock_ = clock_;
    report_store_->set_clock(clock_);
  }

  const ReportConfig* GetReportConfig(uint32_t report_config_id) {
    return report_registry_->Get(kCustomerId, kProjectId, report_config_id);
  }

  std::vector<ReportId> DoProcessOneReportTest(
      uint32_t current_day_index, std::vector<uint32_t> expected_day_indices,
      std::vector<int64_t> expected_creation_time_seconds) {
    ProcessOneReport(*GetReportConfig(1), current_day_index);
    auto started_report_ids = report_starter_->TakeStartedReportIds();
    auto first_day_indices = report_starter_->TakeFirstDayIndices();
    auto last_day_indices = report_starter_->TakeLastDayIndices();
    auto export_names = report_starter_->TakeExportNames();
    size_t expected_num = expected_day_indices.size();
    EXPECT_EQ(expected_num, started_report_ids.size());
    EXPECT_EQ(expected_num, first_day_indices.size());
    EXPECT_EQ(expected_num, last_day_indices.size());
    EXPECT_EQ(expected_num, export_names.size());
    for (size_t i = 0; i < expected_num; i++) {
      uint32_t expected_day_index = expected_day_indices[i];
      std::ostringstream stream;
      stream << "report_1_1_1_" << expected_day_index << "_"
             << expected_day_index;
      std::string expected_export_name = stream.str();
      EXPECT_EQ(expected_creation_time_seconds[i],
                started_report_ids[i].creation_time_seconds());
      EXPECT_EQ(expected_day_index, first_day_indices[i]);
      EXPECT_EQ(expected_day_index, last_day_indices[i]);
      EXPECT_EQ(expected_export_name, export_names[i]);
    }
    return started_report_ids;
  }

 protected:
  std::shared_ptr<DataStore> data_store_;
  std::shared_ptr<ReportStore> report_store_;
  std::shared_ptr<ReportRegistry> report_registry_;
  std::unique_ptr<FakeReportStarter> report_starter_;
  std::unique_ptr<ReportScheduler> scheduler_;
  std::shared_ptr<IncrementingClock> clock_;

  void ProcessOneReport(const ReportConfig& report_config,
                        uint32_t current_day_index) {
    return scheduler_->ProcessOneReport(report_config, current_day_index);
  }
};

TEST_F(ReportSchedulerTest, ProcessOneReport) {
  size_t expected_num = 31;
  std::vector<int64_t> expected_creation_time_seconds;
  std::vector<uint32_t> expected_day_indices;
  for (size_t i = 0; i < expected_num; i++) {
    expected_creation_time_seconds.push_back(kStartingTimeSeconds + 1 + i);
    expected_day_indices.push_back(kCurrentDayIndex - 30 + i);
  }
  std::vector<ReportId> original_started_report_ids = DoProcessOneReportTest(
      kCurrentDayIndex, expected_day_indices, expected_creation_time_seconds);

  /*
  {
    ProcessOneReport(*GetReportConfig(1), kCurrentDayIndex);
    original_started_report_ids = report_starter_->TakeStartedReportIds();
    auto first_day_indices = report_starter_->TakeFirstDayIndices();
    auto last_day_indices = report_starter_->TakeLastDayIndices();
    auto export_names = report_starter_->TakeExportNames();
    EXPECT_EQ(31u, original_started_report_ids.size());
    EXPECT_EQ(31u, first_day_indices.size());
    EXPECT_EQ(31u, last_day_indices.size());
    EXPECT_EQ(31u, export_names.size());
    for (int i = 0; i < 31; i++) {
      uint32_t expected_day_index = kCurrentDayIndex - 30 + i;
      std::ostringstream stream;
      stream << "report_1_1_1_" << expected_day_index << "_"
             << expected_day_index;
      std::string expected_export_name = stream.str();
      EXPECT_EQ(kStartingTimeSeconds + i + 1,
                original_started_report_ids[i].creation_time_seconds());
      EXPECT_EQ(expected_day_index, first_day_indices[i]);
      EXPECT_EQ(expected_day_index, last_day_indices[i]);
      EXPECT_EQ(expected_export_name, export_names[i]);
    }
  }
  */

  clock_->set_time(util::FromUnixSeconds(kStartingTimeSeconds + 600));

  {
    ProcessOneReport(*GetReportConfig(1), kCurrentDayIndex);
    auto started_report_ids = report_starter_->TakeStartedReportIds();
    auto first_day_indices = report_starter_->TakeFirstDayIndices();
    auto last_day_indices = report_starter_->TakeLastDayIndices();
    auto export_names = report_starter_->TakeExportNames();
    EXPECT_EQ(0u, started_report_ids.size());
    EXPECT_EQ(0u, first_day_indices.size());
    EXPECT_EQ(0u, last_day_indices.size());
    EXPECT_EQ(0u, export_names.size());
  }

  for (const auto& report_id : original_started_report_ids) {
    auto status = report_store_->EndReport(report_id, true, "");
    EXPECT_EQ(store::kOK, status);
  }
  clock_->set_time(util::FromUnixSeconds(kStartingTimeSeconds + 1200));

  {
    ProcessOneReport(*GetReportConfig(1), kCurrentDayIndex);
    auto started_report_ids = report_starter_->TakeStartedReportIds();
    auto first_day_indices = report_starter_->TakeFirstDayIndices();
    auto last_day_indices = report_starter_->TakeLastDayIndices();
    auto export_names = report_starter_->TakeExportNames();
    EXPECT_EQ(3u, started_report_ids.size());
    EXPECT_EQ(3u, first_day_indices.size());
    EXPECT_EQ(3u, last_day_indices.size());
    EXPECT_EQ(3u, export_names.size());
    for (int i = 0; i < 3; i++) {
      uint32_t expected_day_index = kCurrentDayIndex - 2 + i;
      std::ostringstream stream;
      stream << "report_1_1_1_" << expected_day_index << "_"
             << expected_day_index;
      std::string expected_export_name = stream.str();
      EXPECT_EQ(kStartingTimeSeconds + 1200 + i + 1,
                started_report_ids[i].creation_time_seconds());
      EXPECT_EQ(expected_day_index, first_day_indices[i]);
      EXPECT_EQ(expected_day_index, last_day_indices[i]);
      EXPECT_EQ(expected_export_name, export_names[i]);
    }
  }
}

}  // namespace analyzer
}  // namespace cobalt
