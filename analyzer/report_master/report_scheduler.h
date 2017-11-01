// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_

#include <memory>

namespace cobalt {
namespace analyzer {

// ReportScheduler manages a background thread that periodically runs reports
// according to their configured schedules.
class ReportScheduler {
 public:
  // |report_store| is used to query the history of generated reports.
  // |analyzer_config| is used to determine report schedules.
  // |report_master_service| is used to kick off new report generation.
  ReportScheduler(std::shared_ptr<store::ReportStore> report_store,
                  std::shared_ptr<config::AnalyzerConfig> analyzer_config,
                  ReportMasterService* report_master_service);

  // The destructor will stop the scheduler thread and wait for it to stop
  // before exiting.
  ~ReportExecutor();

  // Starts the scheduler thread. Destruct this object to stop the thread.
  // This method must be invoked exactly once.
  void Start();

 private:
  // The "Run()" method runs in this thread.
  std::thread worker_thread_;

  std::shared_ptr<store::ReportStore> report_store_;
  std::shared_ptr<config::AnalyzerConfig> analyzer_config_;
  ReportMasterService* report_master_service_;  // not owned
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
