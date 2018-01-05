// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_SERIALIZER_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_SERIALIZER_H_

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/report_master/report_internal.pb.h"
#include "analyzer/report_master/report_rows.h"
#include "config/report_configs.pb.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class ReportSerializer {
 public:
  ReportSerializer(const ReportConfig& report_config,
                   const ReportMetadataLite& metadata,
                   const ReportExportConfig& export_config);

  grpc::Status SerializeReport(const std::vector<ReportRow>& report_rows,
                               std::string* serialized_report_out,
                               std::string* mime_type_out);

  grpc::Status StartSerializingReport(std::ostream* stream);

  grpc::Status AppendRows(size_t max_bytes, ReportRowIterator* row_iterator,
                          std::ostream* stream);

  std::string mime_type() { return mime_type_; }

 private:
  grpc::Status StartSerializingCSVReport(std::ostream* stream);

  grpc::Status AppendCSVRows(size_t max_bytes, ReportRowIterator* row_iterator,
                             std::ostream* stream);

  grpc::Status AppendCSVHeaderRow(std::ostream* stream);

  grpc::Status AppendCSVHistogramHeaderRow(std::ostream* stream);

  grpc::Status AppendCSVJointHeaderRow(std::ostream* stream);

  grpc::Status AppendCSVHeaderRowVariableNames(std::ostream* stream);

  grpc::Status AppendCSVReportRow(const ReportRow& report_row,
                                  std::ostream* stream);

  grpc::Status AppendCSVHistogramReportRow(const HistogramReportRow& report_row,
                                           std::ostream* stream);

  grpc::Status AppendCSVJointReportRow(const JointReportRow& report_row,
                                       std::ostream* stream);

  const ReportConfig report_config_;
  const ReportMetadataLite metadata_;
  const ReportExportConfig export_config_;
  size_t num_columns_;
  std::vector<std::string> fixed_leftmost_column_values_;
  std::string mime_type_;
};

}  // namespace analyzer
}  // namespace cobalt
#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_SERIALIZER_H_
