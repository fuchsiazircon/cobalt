// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_

#include <unordered_map>

#include "config/analyzer_config.h"

namespace cobalt {
namespace analyzer {

class ReportHistoryCache {
 public:
  ~ReportHistoryCache();

  bool InProgress(const ReportConfig& report_config, uint32_t first_day_index,
                  uint32_t last_day_index);

  bool CompletedSuccessfully(const ReportConfig& report_config,
                             uint32_t first_day_index, uint32_t last_day_index);

  void RecordStart(const ReportConfig& report_config, uint32_t first_day_index,
                   uint32_t last_day_index, const std::string& report_id);

 private:
  struct ReportHistory;

  ReportHistory* Get(const ReportConfig& report_config,
                     uint32_t first_day_index, uint32_t last_day_index);

  void Update(const ReportConfig& report_config, uint32_t first_day_index,
              uint32_t last_day_index);

  // The keys of the map represent triples of the form
  // (report_config, firt_day_index, last_day_index).
  std::unordered_map<std::string, std::unique_ptr<ReportHistory> > map_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_HISTORY_CACHE_H_
