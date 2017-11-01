// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_scheduler.h"

#include <utility>

namespace cobalt {
namespace analyzer {

using util::SystemClock;

ReportScheduler::ReportScheduler(
    std::shared_ptr<config::AnalyzerConfig> analyzer_config,
    std::shared_ptr<store::ReportStore> report_store,
    ReportMasterService* report_master_service,
    std::chrono::milliseconds sleep_interval = std::chrono::milliseconds(1000 *
                                                                         60 *
                                                                         10))
    : analyzer_config_(analyzer_config),
      report_store_(report_store),
      report_master_service_(report_master_service),
      clock_(new SystemClock()),
      sleep_interval_(sleep_interval) {}

ReportScheduler::~ReportScheduler() {
  shut_down_ = true;
  if (!scheduler_thread_.joinable()) {
    return;
  }
  scheduler_thread_.join();
}

void ReportScheduler::Start() {
  std::thread t([this] { this->Run(); });
  scheduler_thread_ = std::move(t);
}

void ReportScheduler::Run() {
  while (!shut_down_) {
    Sleep();
    if (shut_down_) {
      return;
    }
    RunReports();
  }
}

}  // namespace analyzer
}  // namespace cobalt
