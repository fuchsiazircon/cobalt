// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_RAW_DUMP_REPORTS_H_
#define COBALT_ANALYZER_REPORT_MASTER_RAW_DUMP_REPORTS_H_

#include <memory>
#include <string>
#include <vector>

#include "analyzer/report_master/report_row_iterator.h"
#include "analyzer/store/observation_store.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class RawDumpReportRowIterator : public ReportRowIterator {
 public:
  RawDumpReportRowIterator(uint32_t customer_id, uint32_t project_id,
                           uint32_t metric_id, uint32_t report_config_id,
                           uint32_t start_day_index, uint32_t end_day_index,
                           std::vector<std::string> parts,
                           bool include_system_profiles);

  virtual ~RawDumpReportRowIterator() = default;

  grpc::Status Reset() override;

  grpc::Status NextRow(const ReportRow** row) override;

  bool HasMoreRows() override;

 private:
  void QueryObservations(std::string pagination_token);
  grpc::Status RawDump(store::ObservationStore::QueryResult* query_result);

  uint32_t customer_id_;
  uint32_t project_id_;
  uint32_t metric_id_;
  uint32_t report_config_id_;
  uint32_t start_day_index_;
  uint32_t end_day_index_;
  std::vector<std::string> parts_;
  bool include_system_profiles_;
  bool have_query_response_;
  store::ObservationStore::QueryResponse query_response_;
  size_t result_index_;
  bool eof_;
  ReportRow next_row_;
  std::shared_ptr<store::ObservationStore> observation_store_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_RAW_DUMP_REPORTS_H_
