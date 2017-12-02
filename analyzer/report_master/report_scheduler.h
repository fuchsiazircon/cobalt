// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_

#include <atomic>
#include <memory>
#include <string>

#include "analyzer/report_master/report_history_cache.h"
#include "analyzer/report_master/report_master_service.h"
#include "analyzer/store/report_store.h"
#include "config/report_config.h"
#include "util/clock.h"

namespace cobalt {
namespace analyzer {

// An abstract interface that allows the real ReportMasterService to be
// mocked out in unit tests of the ReportScheduler.
class ReportStarterInterface {
 public:
  virtual grpc::Status StartReport(const ReportConfig& report_config,
                                   uint32_t first_day_index,
                                   uint32_t last_day_index,
                                   const std::string& export_name,
                                   ReportId* report_id_out) = 0;

  virtual ~ReportStarterInterface() = default;
};

// An implementation of ReportStarterInterface that delegates to an instance
// of ReportMasterService. This is the implementation used in production.
class ReportStarter : public ReportStarterInterface {
 public:
  explicit ReportStarter(ReportMasterService* report_master_service);
  virtual ~ReportStarter() = default;
  grpc::Status StartReport(const ReportConfig& report_config,
                           uint32_t first_day_index, uint32_t last_day_index,
                           const std::string& export_name,
                           ReportId* report_id_out) override;

 private:
  ReportMasterService* report_master_service_;  // not owned
};

// ReportScheduler periodically runs reports according to their configured
// schedules.
//
// Report configurations are registered within Cobalt using ReportConfig
// proto messages which are made available to this class via the provided
// ReportRegistry instance. A ReportConfig contains two fields that are
// relevent to report scheduling: |aggreggation_epoch_type| and
// |report_delay_days|. TODO(rudominer) |report_delay_days| There are three EpochTypes: DAY, WEEK and MONTH.
//
// The DAY epoch type means to run a report every day covering observations
// from some earlier day. The report_delay_days field indicates how many days
// to wait before running the report.
//
// The algorithm is as follows. A single background thread called the scheduler
// thread loops forever, sleeping for a while (by default 17 minutes) and then
// waking up and iteratively processing all of the registered report
// configurations. Processing of a single report configuration depends on it's
// |aggregation_epoch_type| of which there are three: DAY, WEEK, MONTH. The DAY
// epoch type is the only one which is implemented at this time and we restrict
// the remainder of this description to that.
//
// The DAY epoch type means that each report aggregates the set of Observations
// from a single day, and there is a report for each day. Each Observation sent
// from an Encoder client is tagged with a |day_index| that determines on which
// day the Observation is considered to have occurred. (We use a day index
// rather than a timestamp for privacy reasons.) The day_index is computed
// relative to a timezone specified in the MetricConfig--it is not necessarily
// the local timezone of the device on which the Observation occurred.
//
// Processing of a single report configuration with a DAY aggregation epoch
// type proceeds as follows. First the *current day index* is computed. This
// is always computed relative to the UTC timezone. Next we consider an interval
// of day indices [a, b] where b = the current day index and where
// a = b - FLAGS_daily_report_makeup_days. By default the value of this flag
// is 30 and so the interval [a, b] includes 31 days.



//Then we consider an interval
// of day indices [a, b] where b = the current day index and where a is the
// current day index minus the
//
//
/////////////////////////////////////////////////////////////////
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
  // TODO(rudominer) Rewrite this description.
  // |report_registry| contains the registered ReportConfigs. This determines
  // which reports to run and their schedules. This data is "live": The
  // registered ReportConfigs are re-read periodically (based on the parameter
  // |sleep_interval|).
  //
  // |report_store| is used to query the history of generated reports in order
  // to determine whether a report needs to be run.
  //
  // |report_master_service| is used to generate reports. ReportScheduler does
  // not take ownership of report_master_service, which must remain valid until
  // after ReportScheduler is destructed.
  //
  // |sleep_interval| determines the frequency with which ReportScheduler
  // re-reads the registered reports in |analyzer_config| and checks
  // to see if it is time to generate a report. Optional, defaults to 17
  // minutes.
  ReportScheduler(std::shared_ptr<config::ReportRegistry> report_registry,
                  std::shared_ptr<store::ReportStore> report_store,
                  ReportStarterInterface* report_starter,
                  std::chrono::milliseconds sleep_interval =
                      std::chrono::milliseconds(1000 * 60 * 17));

  // The destructor will stop the scheduler thread and wait for it to stop
  // before exiting.
  ~ReportScheduler();

  // Starts the scheduler thread. Destruct this object to stop the thread.
  // This method must be invoked exactly once.
  void Start();

 private:
  friend class ReportSchedulerTest;

  // The main function that runs in the ReportScheduler's scheduler thread.
  // Loops forever, repeatedly invoking Sleep() and ProcessReports() until
  // shut_down_ is set true.
  void Run();

  // Sleeps for |sleep_interval_| time, or until |shut_down_| is set true.
  void Sleep();

  uint32_t CurrentDayIndex();

  // Iterates through all of the registered report configs, invoking
  // ProcessOneReport() on each.
  void ProcessReports();

  // Invokes ProcessDailyReport, ProcessWeeklyReport or ProcessMonthlyReport
  // as appropriate.
  void ProcessOneReport(const ReportConfig& report_config,
                        uint32_t current_day_index);

  // Process one daily report. For each day over the previous 30 days
  // (this may be overridden by FLAGS_daily_report_makeup_days), invokes
  // ShouldStartDailyReportNow() and if that method returns true then invokes
  // StartReportNow().
  void ProcessDailyReport(const ReportConfig& report_config,
                          uint32_t current_day_index);

  // Not currently implemented.
  void ProcessWeeklyReport(const ReportConfig& report_config,
                           uint32_t current_day_index);
  // Not currently implemented.
  void ProcessMonthlyReport(const ReportConfig& report_config,
                            uint32_t current_day_index);

  bool ShouldStartDailyReportNow(const ReportConfig& report_config,
                                 uint32_t day_index,
                                 uint32_t current_day_index);

  void StartReportNow(const ReportConfig& report_config,
                      uint32_t first_day_index, uint32_t last_day_index);

  std::string ReportExportName(const ReportConfig& report_config,
                               uint32_t first_day_index,
                               uint32_t last_day_index);

  // The clock is abstracted so that friend tests can set a non-system clock.
  std::shared_ptr<util::ClockInterface> clock_;

  // The "Run()" method runs in this thread.
  std::thread scheduler_thread_;

  std::shared_ptr<config::ReportRegistry> report_registry_;
  ReportStarterInterface* report_starter_;  // not owned
  std::unique_ptr<ReportHistoryCache> report_history_;

  // How much time to sleep during the Sleep() method.
  std::chrono::milliseconds sleep_interval_;

  std::atomic<bool> shut_down_;

  // Protects  shut_down_
  std::mutex mutex_;

  std::condition_variable shut_down_notifier_;  // Protected by mutex_.
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_SCHEDULER_H_
