// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_

#include <memory>
#include <string>
#include <unordered_map>

#include "analyzer/report_master/report_internal.pb.h"
#include "analyzer/store/report_store.h"
#include "config/analyzer_config.h"

namespace cobalt {
namespace analyzer {

class ReportHistoryCache {
 public:
  ReportHistoryCache(uint32_t day_index_lower_bound,
                     std::shared_ptr<store::ReportStore> report_store);
  ~ReportHistoryCache();

  bool InProgress(const ReportConfig& report_config, uint32_t first_day_index,
                  uint32_t last_day_index);

  bool CompletedSuccessfully(const ReportConfig& report_config,
                             uint32_t first_day_index, uint32_t last_day_index);

  // Invoking this method is more efficient than invoking both
  // CompletedSuccessfully() and InProgress() as doing the latter may cause
  // two reads of the ReportStore.
  bool CompletedSuccessfullyOrInProgress(const ReportConfig& report_config,
                                         uint32_t first_day_index,
                                         uint32_t last_day_index);

  void RecordStart(const ReportConfig& report_config, uint32_t first_day_index,
                   uint32_t last_day_index, const ReportId& report_id);

 private:
  struct ReportHistory;

  ReportHistory* GetHistory(const ReportConfig& report_config,
                            uint32_t first_day_index, uint32_t last_day_index);

  bool WasQueryPerformed(const ReportConfig& report_config);

  void SetQueryPerformed(const ReportConfig& report_config);

  void Refresh(const ReportConfig& report_config, uint32_t first_day_index,
               uint32_t last_day_index);

  void QueryCompletedReports(const ReportConfig& report_config);

  int64_t query_interval_start_time_seconds_;

  // The keys of the map represent triples of the form
  // (report_config_id, firt_day_index, last_day_index).
  std::unordered_map<std::string, std::unique_ptr<ReportHistory> > history_map_;

  // We only need to perform a full query for a given report config ID one time
  // in the lifetime of this instance. The keys to this map represent
  // report config IDs and an entry in the map indicates the query has been
  // performed.
  std::unordered_map<std::string, bool> query_performed_;

  std::shared_ptr<store::ReportStore> report_store_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_
