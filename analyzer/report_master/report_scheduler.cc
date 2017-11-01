// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_scheduler.h"

#include <utility>

#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

using util::SystemClock;

ReportScheduler::ReportScheduler(
    std::shared_ptr<config::AnalyzerConfig> analyzer_config,
    std::shared_ptr<store::ReportStore> report_store,
    ReportMasterService* report_master_service,
    std::chrono::milliseconds sleep_interval)
    : analyzer_config_(analyzer_config),
      report_store_(report_store),
      report_master_service_(report_master_service),
      clock_(new SystemClock()),
      sleep_interval_(sleep_interval) {}

ReportScheduler::~ReportScheduler() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    shut_down_ = true;
    if (!scheduler_thread_.joinable()) {
      return;
    }
  }
  scheduler_thread_.join();
}

void ReportScheduler::Start() {
  std::lock_guard<std::mutex> lock(mutex_);
  shut_down_ = false;
  std::thread t([this] { this->Run(); });
  scheduler_thread_ = std::move(t);
}

void ReportScheduler::Run() {
  while (!shut_down_) {
    Sleep();
    if (shut_down_) {
      return;
    }
    DoReports();
  }
}

void ReportScheduler::Sleep() {
  // Note: We invoke the real system clock here, not clock_->now().
  // This is because even in a test we want to use the real system clock to
  // compute wakeup_time because std::condition_varaible::wait_until() always
  // uses the real system clock. A test is able to control the sleep time by
  // setting the value of sleep_interval_.
  auto wakeup_time = std::chrono::system_clock::now() + sleep_interval_;
  VLOG(3) << "ReportScheduler sleeping for " << sleep_interval_.count() << "ms";
  std::unique_lock<std::mutex> lock(mutex_);
  // Sleep until wakeup_time or shutd_down_ = true.
  shut_down_notifier_.wait_until(lock, wakeup_time,
                                 [this] { return this->shut_down_.load(); });
}

void ReportScheduler::DoReports() {
  for (const ReportConfig& report_config :
       *analyzer_config_->report_configs()) {
    if (shut_down_) {
      return;
    }
    if (ShouldStartReportNow(report_config)) {
      StartReportNow(report_config);
    }
  }
}

bool ReportScheduler::ShouldStartReportNow(const ReportConfig& report_config) {
  // TODO(rudominer) Implement this.
  return false;
}

void ReportScheduler::StartReportNow(const ReportConfig& report_config,
                                     uint32_t first_day_index,
                                     uint32_t last_day_index) {
  // TODO(rudominer) We need one of two strategies
  // (a) Here we capture the ID of the report, wait for it to be finished
  //     and write its data to a CSV file. OR
  // (b) Have ReportExecutor also write the data to a CSV file.
  StartReportRequest start_request;
  start_request.set_customer_id(report_config.customer_id());
  start_request.set_project_id(report_config.project_id());
  start_request.set_report_config_id(report_config.id());
  start_request.set_first_day_index(first_day_index);
  start_request.set_last_day_index(last_day_index);
  StartReportResponse start_response;
  auto status = report_master_service_->StartReport(nullptr, &start_request,
                                                    &start_response);
}

}  // namespace analyzer
}  // namespace cobalt
