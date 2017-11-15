// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_EXPORTER_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_EXPORTER_H_

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/report_master/report_internal.pb.h"
#include "config/report_configs.pb.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class ReportExporter {
 public:
  ReportExporter();

  grpc::Status ExportReport(const ReportConfig& report_config,
                            const ReportMetadataLite& metadata,
                            const std::vector<ReportRow>& report_rows);

 private:
  friend class ReportExporterTest;

  grpc::Status ExportReportOnce(const ReportConfig& report_config,
                                const ReportMetadataLite& metadata,
                                const ReportExportConfig& export_config,
                                const std::vector<ReportRow>& report_rows);

  grpc::Status SerializeReportToCSV(const ReportConfig& report_config,
                                    const ReportMetadataLite& metadata,
                                    const std::vector<ReportRow>& report_rows,
                                    std::string* serialized_report_out,
                                    std::string* mime_type_out);

  grpc::Status AppendCSVHeaderRow(const ReportConfig& report_config,
                                  const ReportMetadataLite& metadata,
                                  size_t* num_columns_out,
                                  std::ostringstream* stream);

  grpc::Status AppendCSVHistogramHeaderRow(const ReportConfig& report_config,
                                           const ReportMetadataLite& metadata,
                                           size_t* num_columns_out,
                                           std::ostringstream* stream);

  grpc::Status AppendCSVJointHeaderRow(const ReportConfig& report_config,
                                       const ReportMetadataLite& metadata,
                                       size_t* num_columns_out,
                                       std::ostringstream* stream);

  grpc::Status AppendCSVHeaderRowVariableNames(
      const ReportConfig& report_config, const ReportMetadataLite& metadata,
      std::ostringstream* stream);

  grpc::Status AppendCSVReportRow(const ReportRow& report_row,
                                  size_t num_columns,
                                  std::ostringstream* stream);

  grpc::Status AppendCSVHistogramReportRow(const HistogramReportRow& report_row,
                                           size_t num_columns,
                                           std::ostringstream* stream);

  grpc::Status AppendCSVJointReportRow(const JointReportRow& report_row,
                                       size_t num_columns,
                                       std::ostringstream* stream);

  grpc::Status ExportReportToGCS(const GCSExportLocation& location,
                                 const ReportMetadataLite& metadata,
                                 const std::string& mime_type,
                                 const std::string& serialized_report);
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_EXPORTER_H_
