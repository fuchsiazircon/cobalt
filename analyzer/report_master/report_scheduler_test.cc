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
#include "gflags/gflags.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "util/datetime_util.h"

namespace cobalt {
namespace analyzer {

DECLARE_uint32(daily_report_makeup_days);

using config::ReportRegistry;
using store::DataStore;
using store::MemoryStore;
using store::ReportStore;
using util::IncrementingClock;

namespace {
const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;
const uint32_t kReportConfigId = 42;
const uint32_t kFirstDayIndex = 12345;
const uint32_t kReportFinalizationDays = 3;
const uint32_t kStartingTimeSeconds =
    kFirstDayIndex * util::kNumUnixSecondsPerDay;
const uint32_t kTenMinutes = 600;

const char* kReportConfigText = R"(
element {
  customer_id: 1
  project_id: 1
  id: 42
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
  explicit FakeReportStarter(std::shared_ptr<ReportStore> report_store)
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

  const ReportConfig* GetReportConfig() {
    return report_registry_->Get(kCustomerId, kProjectId, kReportConfigId);
  }

  std::vector<ReportId> DoProcessOneReportTest(
      uint32_t current_day_index, std::vector<uint32_t> expected_day_indices) {
    ProcessOneReport(*GetReportConfig(), current_day_index);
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
      stream << "report_1_1_42_" << expected_day_index << "_"
             << expected_day_index;
      std::string expected_export_name = stream.str();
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
  // The first time we run ProcessOneReport(), the ReportStore and the
  // ReportHistoryCache are empty. We should start one report for the current
  // day and one for each of the makeup days.
  uint32_t current_day_index = kFirstDayIndex;
  std::vector<uint32_t> expected_day_indices;
  for (uint32_t day_index = current_day_index - FLAGS_daily_report_makeup_days;
       day_index <= current_day_index; day_index++) {
    expected_day_indices.push_back(day_index);
  }
  auto started_report_ids =
      DoProcessOneReportTest(current_day_index, expected_day_indices);

  // Now advance time by 10 minutes.
  int64_t current_time = kStartingTimeSeconds + kTenMinutes;
  clock_->set_time(util::FromUnixSeconds(current_time));

  // Its still the same day and none of the previously started reports have
  // completed, so this time ProcessOneReport() should not start any reports.
  expected_day_indices.clear();
  DoProcessOneReportTest(current_day_index, expected_day_indices);

  // Now complete all of the previously started reports. Suppose the first
  // one failed but all other ones succeeded.
  bool success = false;
  for (const auto& report_id : started_report_ids) {
    EXPECT_EQ(store::kOK, report_store_->EndReport(report_id, success, ""));
    success = true;
  }

  // Advance time by 10 minutes again.
  current_time += kTenMinutes;
  clock_->set_time(util::FromUnixSeconds(current_time));

  // This time ProcessOneReport() should only start a new report for the
  // days during the finalization period, and one for the report that failed.
  expected_day_indices.clear();
  expected_day_indices.push_back(current_day_index -
                                 FLAGS_daily_report_makeup_days);
  for (uint32_t day_index = current_day_index - kReportFinalizationDays + 1;
       day_index <= current_day_index; day_index++) {
    expected_day_indices.push_back(day_index);
  }
  started_report_ids =
      DoProcessOneReportTest(current_day_index, expected_day_indices);

  // Now successfully complete all of the previously started reports.
  for (const auto& report_id : started_report_ids) {
    EXPECT_EQ(store::kOK, report_store_->EndReport(report_id, true, ""));
  }

  // Advance time by 10 minutes again.
  current_time += kTenMinutes;
  clock_->set_time(util::FromUnixSeconds(current_time));

  // This time ProcessOneReport() should only start a new report for the
  // days during the finalization period.
  expected_day_indices.clear();
  for (uint32_t day_index = current_day_index - kReportFinalizationDays + 1;
       day_index <= current_day_index; day_index++) {
    expected_day_indices.push_back(day_index);
  }
  started_report_ids =
      DoProcessOneReportTest(current_day_index, expected_day_indices);

  // Now advance time by 24 hours.
  current_time += util::kNumUnixSecondsPerDay;
  clock_->set_time(util::FromUnixSeconds(current_time));
  current_day_index++;

  // None of the previously started reports from yesterday have completed.
  // This time ProcessOneReport() should only start a new report for the new
  // day.
  expected_day_indices.clear();
  expected_day_indices.push_back(current_day_index);
  DoProcessOneReportTest(current_day_index, expected_day_indices);

  // Now successfully complete all of the reports started yesterday.
  for (const auto& report_id : started_report_ids) {
    EXPECT_EQ(store::kOK, report_store_->EndReport(report_id, true, ""));
  }

  // Advance time by 10 minutes again.
  current_time += kTenMinutes;
  clock_->set_time(util::FromUnixSeconds(current_time));

  // This time ProcessOneReport() should only start a new report for the
  // days during the finalization period, excluding the current day since
  // the report we started 10 minutes ago never finished.
  expected_day_indices.clear();
  for (uint32_t day_index = current_day_index - kReportFinalizationDays + 1;
       day_index < current_day_index; day_index++) {
    expected_day_indices.push_back(day_index);
  }
  started_report_ids =
      DoProcessOneReportTest(current_day_index, expected_day_indices);
}

}  // namespace analyzer
}  // namespace cobalt
