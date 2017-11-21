// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_history_cache.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/store/memory_store.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

using store::DataStore;
using store::MemoryStore;
using store::ReportStore;

namespace {
uint32_t kDayIndexLowerBound = 12345;
uint32_t kCustomerId = 1;
uint32_t kProjectId = 1;

ReportConfig MakeReportConfig(uint32_t id) {
  ReportConfig report_config;
  report_config.set_customer_id(kCustomerId);
  report_config.set_project_id(kProjectId);
  report_config.set_id(id);
  return report_config;
}

ReportId MakeReportId(uint32_t report_config_id) {
  ReportId report_id;
  report_id.set_customer_id(kCustomerId);
  report_id.set_project_id(kProjectId);
  report_id.set_report_config_id(report_config_id);
  return report_id;
}

}  // namespace

class ReportHistoryCacheTest : public ::testing::Test {
 public:
  void SetUp() {
    data_store_.reset(new MemoryStore());
    report_store_.reset(new ReportStore(data_store_));
    cache_.reset(new ReportHistoryCache(kDayIndexLowerBound, report_store_));
  }

  // Tests the method ReportHistoryCache::InProgress() in various scenarios:
  // At first the ReportStore is empty. Then a report for report_config_1 is
  // started for the given |day_index|. Then the report is completed either
  // successfully or not depending on the value of |success|. In all cases
  // we invoke
  // report_store_->InProgress(report_config_1_, day_index, day_index).
  void DoInProgressTest(uint32_t day_index, bool success) {
    // When no reports have been started then no reports are in progress.
    EXPECT_FALSE(cache_->InProgress(report_config_1_, day_index, day_index));

    // Start a report for report_config 1.
    ReportId report_id = MakeReportId(1);
    report_store_->StartNewReport(day_index, day_index, false, "", HISTOGRAM,
                                  std::vector<uint32_t>{}, &report_id);

    // The cache does not know that any reports are in progress.
    EXPECT_FALSE(cache_->InProgress(report_config_1_, day_index, day_index));

    // Tell the cache that a report has started.
    cache_->RecordStart(report_config_1_, day_index, day_index, report_id);

    // Now the cache knows that a report is in progress.
    EXPECT_TRUE(cache_->InProgress(report_config_1_, day_index, day_index));

    // End the report either successfully or not.
    report_store_->EndReport(report_id, success, "");

    // The cache will query to learn that the report is no longer in progress.
    EXPECT_FALSE(cache_->InProgress(report_config_1_, day_index, day_index));
  }

  // Tests the method ReportHistoryCache::CompletedSuccessfullyOrInProgress()
  // in various scenarios: First the initial sate of the ReportStore is
  // used. |expected_initial_val| specifes the value we expect
  // CompletedSuccessfullyOrInProgress() to return initially.
  // Then a non-one-off report is started for report_config_1.
  // Then the report is completed either successfully or not depending on the
  // value of |success|. In all cases we invoke
  //  cache_->InProgress(report_config_1_, day_index, day_index).
  void DoCompletedSuccessfullyOrInProgressTest(bool expected_initial_val,
                                               uint32_t day_index,
                                               bool success) {
    // Check the expected initial value.
    EXPECT_EQ(expected_initial_val,
              cache_->CompletedSuccessfullyOrInProgress(report_config_1_,
                                                        day_index, day_index));

    // Start a non-one-off report for report_config 1.
    ReportId report_id = MakeReportId(1);
    report_store_->StartNewReport(day_index, day_index, false, "", HISTOGRAM,
                                  std::vector<uint32_t>{}, &report_id);

    // The cache does not know that a report is in progress. But if it is
    // known that a report completed successfully that doesn't matter.
    EXPECT_EQ(expected_initial_val,
              cache_->CompletedSuccessfullyOrInProgress(report_config_1_,
                                                        day_index, day_index));

    // Tell the cache that a reort has started.
    cache_->RecordStart(report_config_1_, day_index, day_index, report_id);

    // Now the cache knows that a report is in progress.
    EXPECT_TRUE(cache_->CompletedSuccessfullyOrInProgress(
        report_config_1_, day_index, day_index));

    // End the report either successfully or not.
    report_store_->EndReport(report_id, success, "");

    // The cache will query to learn that the report is no longer in progress
    // and terminated either successfully or not. But if it is known that a
    // report completed successfully that doesn't matter.
    EXPECT_EQ(expected_initial_val || success,
              cache_->CompletedSuccessfullyOrInProgress(report_config_1_,
                                                        day_index, day_index));
  }

  // Invokes DoCompletedSuccessfullyOrInProgressTest() using an empty intial
  // ReportStore. The expected_initial_val in this case is false.
  void DoEmptyStoreCompletedSuccessfullyOrInProgressTest(uint32_t day_index,
                                                         bool success) {
    // When no reports have been started then the initial value of
    // CompletedSuccessfullyOrInProgress() should be false.
    DoCompletedSuccessfullyOrInProgressTest(false, day_index, success);
  }

  // Invokes DoCompletedSuccessfullyOrInProgressTest() using an initial
  // ReportStore in which a report for report_config_1 has been started
  // and completed. |one_off| determines whether or not this initial report
  // is a one-off report. |initial_success| determines whether or not this
  // initial report completed successfully.
  void DoPreviousCompletionCompletedSuccessfullyOrInProgressTest(
      bool one_off, bool initial_success, uint32_t day_index, bool success) {
    // Start a  report for report_config 1.
    ReportId report_id = MakeReportId(1);
    report_store_->StartNewReport(day_index, day_index, one_off, "", HISTOGRAM,
                                  std::vector<uint32_t>{}, &report_id);
    report_store_->EndReport(report_id, initial_success, "");

    // The first invocation of CompletedSuccessfullyOrInProgress() should
    // return true just in case the previously completed report was not
    // a one-off report and was completed successfully.
    bool expected_initial_val = !one_off && initial_success;
    DoCompletedSuccessfullyOrInProgressTest(expected_initial_val, day_index,
                                            success);
  }

 protected:
  std::shared_ptr<DataStore> data_store_;
  std::shared_ptr<ReportStore> report_store_;
  std::unique_ptr<ReportHistoryCache> cache_;
  ReportConfig report_config_1_ = MakeReportConfig(1);
  ReportConfig report_config_2_ = MakeReportConfig(2);
};

TEST_F(ReportHistoryCacheTest, InProgressTest) {
  { DoInProgressTest(kDayIndexLowerBound, true); }
  { DoInProgressTest(kDayIndexLowerBound, false); }
  { DoInProgressTest(kDayIndexLowerBound + 1, true); }
  { DoInProgressTest(kDayIndexLowerBound + 1, false); }
  { DoInProgressTest(kDayIndexLowerBound + 30, true); }
  { DoInProgressTest(kDayIndexLowerBound + 30, false); }
}

TEST_F(ReportHistoryCacheTest,
       EmptyStoreCompletedSuccessfullyOrInProgressTest) {
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound,
                                                      true);
  }
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound,
                                                      false);
  }
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound + 1,
                                                      true);
  }
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound + 1,
                                                      false);
  }
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound + 30,
                                                      true);
  }
  {
    DoEmptyStoreCompletedSuccessfullyOrInProgressTest(kDayIndexLowerBound + 30,
                                                      false);
  }
}

}  // namespace analyzer
}  // namespace cobalt
