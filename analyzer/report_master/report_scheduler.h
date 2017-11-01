// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_

#include <atomic>
#include <memory>

#include "analyzer/store/report_store.h"
#include "config/analyzer_config.h"
#include "util/clock.h"

namespace cobalt {
namespace analyzer {

// ReportScheduler periodically runs reports according to their configured
// schedules.
//
// Report configurations are registered within Cobalt using ReportConfig
// proto messages which are made available to this class via the provided
// AnalyzerConfig instance. A ReportConfig contains two fields that specify
// when to run reports:
// |aggreggation_epoch_type| and |report_delay_days|. There are three
// EpochTypes: DAY, WEEK and MONTH.
//
// The DAY epoch type means to run a report every day covering observations
// from some earlier day. The report_delay_days field indicates how many days
// to wait before running the report.
//
// Each Observation sent from an Encoder client is tagged with a |day_index|
// indicating which day the Observation corresponds to. The |day_index|
// is computed based on some time zone (specified in a MetricConfig), not
// necessarily the local time zone of the Encoder client. The ReportScheduler
// always uses its local runtime timezone to compute the current day index. A
// report for all Observations tagged with day_index = n will be run by
// the ReportScheduler on or after the day with
// day_index = n + report_delay_days. The ReportScheduler will attempt to
// run the report on the day with day_index = n + report_delay_days but if that
// does not succeed then the ReportScheduler may also attempt to run that report
// on a later day.
//
// For example suppose that ReportConfig x specifies metric y,
// aggregation_epoch_type = DAY and report_delay_days = 3. Then the
// ReportScheduler will attempt to run a report for ReportConfig x every
// day, aggregating some Observations for metric y. Such a report covering
// all Observations for metric y that are tagged with day_index = 17137 will be
// run on the  day which, in the local timezone of the ReportScheduler, has day
// index = 17140 if possible, but if that does not succeed the ReportScheduler
// may also attempt to run this report on a later day.
//
// In order to ensure that all Observations for a given day have been collected
// prior to running a report for that day, it is best if report_delay_days >= 2,
// and we may want report_delay_days even larger if Observations are being
// delayed due to the Shuffler's thresholding.
//
// A WEEK epoch type means to run a report every week, covering observations
// from some earlier week. A week is defined to be a seven day period
// from Sunday to Saturday. Each Observation is tagged with a day_index and that
// implicitly associates each Observation with a day-of-the-week as well.
// The report_delay_days is again used to determine the first day, after the
// end of a week, when a report for that week may be run.
//
// A MONTH epoch type means to run a report every month, covering observations
// from some earlier month. A month is defined to be the set of
// days in a single month of the Gregorian calendar, e.g. March of 2017. Each
// Observation is tagged with a day_index and that implicitly associates each
// Observation with a month. The report_delay_days is again used to determine
// the first day, after the end of a month, when a report for that month may
// be run.
//
// Usage: Construct a ReportScheduler and then invoke Start(), which returns
// immediately. ReportScheduler has a background scheduler thread that runs
// until the instance of ReportScheduler is destructed. The scheduler thread
// determines when it is time to run a report and it uses an instance of
// ReportMasterService to run reports when it is time.
class ReportScheduler {
 public:
  // |analyzer_config| contains the registered ReportConfigs. This determines
  // which reports to run and their schedules.
  //
  // |report_store| is used to query the history of generated reports in order
  // to determine whether a report needs to be run.

  // |report_master_service| is used to generate reports. ReportScheduler does
  // not take ownership of report_master_service, which must remain valid until
  // after ReportScheduler is destructed.
  ReportScheduler(std::shared_ptr<config::AnalyzerConfig> analyzer_config,
                  std::shared_ptr<store::ReportStore> report_store,
                  ReportMasterService* report_master_service,
                  std::chrono::milliseconds sleep_interval =
                      std::chrono::milliseconds(1000 * 60 * 10));

  // The destructor will stop the scheduler thread and wait for it to stop
  // before exiting.
  ~ReportExecutor();

  // Starts the scheduler thread. Destruct this object to stop the thread.
  // This method must be invoked exactly once.
  void Start();

 private:
  // The main function that runs in the ReportScheduler's scheduler thread.
  // Loops forever. Wakes up every 10 minutes and runs whatever reports need
  // to be run. Exits when shut_down_ is set true.
  void Run();

  void Sleep();

  // The "Run()" method runs in this thread.
  std::thread scheduler_thread_;

  // Set shut_down to true in order to stop "Run()".
  std::atomic<bool> shut_down_;

  std::shared_ptr<store::ReportStore> report_store_;
  std::shared_ptr<config::AnalyzerConfig> analyzer_config_;
  ReportMasterService* report_master_service_;  // not owned

  // The clock is abstracted so that friend tests can set a non-system clock.
  std::unique_ptr<util::ClockInterface> clock_;

  std::chrono::milliseconds sleep_between_attempts

      // The value with which we will initialize sleep_between_attempts. This
      // is exposed to friend tests so that they can set it to a smaller value.

      // How much time to sleep betwe
      std::chrono::milliseconds sleep_interval_ =
          std::chrono::milliseconds(1000 * 60 * 10);
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
