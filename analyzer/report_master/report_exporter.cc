// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_exporter.h"

#include <memory>
#include <sstream>

#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

ReportExporter::ReportExporter() {}

grpc::Status ReportExporter::ExportReport(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    const std::vector<ReportRow>& report_rows) {
  if (metadata.export_name().empty()) {
    // If we were not told to export this report, there is nothing to do.
    return grpc::Status::OK;
  }
  if (report_config.export_configs_size() == 0) {
    // If the report config doesn't specify how it should be exported,
    // there is nothing to do.
    return grpc::Status::OK;
  }
  grpc::Status overall_status = grpc::Status::OK;
  for (const auto& export_config : report_config.export_configs()) {
    auto status =
        ExportReportOnce(report_config, metadata, export_config, report_rows);
    if (!status.ok()) {
      overall_status = status;
    }
  }
  return overall_status;
}

grpc::Status ReportExporter::ExportReportOnce(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    const ReportExportConfig& export_config,
    const std::vector<ReportRow>& report_rows) {
  std::string serialized_report;
  std::string mime_type;
  auto serialization_case = export_config.export_serialization_case();
  switch (serialization_case) {
    case ReportExportConfig::kCsv:
      SerializeReportToCSV(report_config, metadata, report_rows,
                           &serialized_report, &mime_type);
      break;

    default: {
      std::ostringstream stream;
      stream << "Unrecognized export_serialization: " << serialization_case;
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INTERNAL, message);
    }
  }
  auto location_case = export_config.export_location_case();
  switch (location_case) {
    case ReportExportConfig::kGcs:
      return ExportReportToGCS(export_config.gcs(), metadata, mime_type,
                               serialized_report);
      break;

    default: {
      std::ostringstream stream;
      stream << "Unrecognized export_location: " << location_case;
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INTERNAL, message);
    }
  }
}

grpc::Status ReportExporter::SerializeReportToCSV(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    const std::vector<ReportRow>& report_rows,
    std::string* serialized_report_out, std::string* mime_type_out) {
  *mime_type_out = "text/csv";
  std::ostringstream stream;
  auto status = AppendCSVHeaderRow(report_config, metadata, &stream);
  if (!status.ok()) {
    return status;
  }
  size_t num_columns = metadata.variable_indices_size();
  for (const ReportRow& row : report_rows) {
    auto status = AppendCSVReportRow(row, num_columns, &stream);
    if (!status.ok()) {
      return status;
    }
  }
  *serialized_report_out = stream.str();
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVHeaderRow(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    std::ostringstream* stream) {
  switch (metadata.report_type()) {
    case HISTOGRAM:
      return AppendCSVHistogramHeaderRow(report_config, metadata, stream);
      break;

    case JOINT:
      return AppendCSVJointHeaderRow(report_config, metadata, stream);
      break;

    default: {
      std::ostringstream error_stream;
      error_stream << "Unrecognized report type: " << metadata.report_type();
      std::string message = error_stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INTERNAL, message);
    }
  }
}

grpc::Status ReportExporter::AppendCSVHistogramHeaderRow(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    std::ostringstream* stream) {
  if (metadata.variable_indices_size() == 0) {
    std::ostringstream error_stream;
    error_stream << "metadata has empty variable_indices";
    std::string message = error_stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }

  auto status =
      AppendCSVHeaderRowVariableNames(report_config, metadata, stream);
  if (!status.ok()) {
    return status;
  }

  // Append the "std err" column header.
  (*stream) << ","
            << "std err" << std::endl;
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVJointHeaderRow(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    std::ostringstream* stream) {
  return grpc::Status(grpc::UNIMPLEMENTED,
                      "Joint reports are not implemented.");
}

grpc::Status ReportExporter::AppendCSVHeaderRowVariableNames(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    std::ostringstream* stream) {
  bool first_column = true;
  for (int index : metadata.variable_indices()) {
    if (first_column) {
      first_column = false;
    } else {
      (*stream) << ",";
    }
    if (index >= report_config.variable_size()) {
      std::ostringstream error_stream;
      error_stream << "Variable index out-of-bounds: " << index;
      std::string message = error_stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INTERNAL, message);
    }
    (*stream) << report_config.variable(index).metric_part();
  }
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVReportRow(const ReportRow& report_row,
                                                size_t num_columns,
                                                std::ostringstream* stream) {
  auto row_type = report_row.row_type_case();
  switch (row_type) {
    case ReportRow::kHistogram:
      return AppendCSVHistogramReportRow(report_row.histogram(), num_columns,
                                         stream);
      break;

    case ReportRow::kJoint:
      return AppendCSVJointReportRow(report_row.joint(), num_columns, stream);
      break;

    default: {
      std::ostringstream stream;
      stream << "Unrecognized row_type: " << row_type;
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INTERNAL, message);
    }
  }
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVHistogramReportRow(
    const HistogramReportRow& report_row, size_t num_columns,
    std::ostringstream* stream) {
  // TODO(rudominer) Implement this.
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVJointReportRow(
    const JointReportRow& report_row, size_t num_columns,
    std::ostringstream* stream) {
  return grpc::Status(grpc::UNIMPLEMENTED,
                      "Joint reports are not implemented.");
}

grpc::Status ReportExporter::ExportReportToGCS(
    const GCSExportLocation& location, const ReportMetadataLite& metadata,
    const std::string& mime_type, const std::string& serialized_report) {
  // TODO(rudominer) Implement this.
  return grpc::Status::OK;
}

}  // namespace analyzer
}  // namespace cobalt
