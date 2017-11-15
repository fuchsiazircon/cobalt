// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_exporter.h"

#include <memory>
#include <sstream>

#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

namespace {
bool ShouldSkipRow(const HistogramReportRow& report_row) {
  if (report_row.value().data_case() == ValuePart::kIndexValue &&
      report_row.label().empty() &&
      std::abs(report_row.count_estimate()) < 0.0001) {
    return true;
  }
  return false;
}

std::string ValueToString(const ValuePart& value) {
  switch (value.data_case()) {
    case ValuePart::kStringValue:
      return value.string_value();

    case ValuePart::kIntValue:
      return std::to_string(value.int_value());

    case ValuePart::kBlobValue:
      return "<BLOB>";

    case ValuePart::kIndexValue: {
      std::ostringstream stream;
      stream << "<index " << value.index_value() << ">";
      return stream.str();
    }

    default:
      return "<Unrecongized value data type>";
  }
}

std::string FloatToString(float x) {
  int sz = std::snprintf(nullptr, 0, "%.3f", x);
  std::vector<char> buf(sz + 1);  // note +1 for null terminator
  std::snprintf(&buf[0], buf.size(), "%.3f", x);
  std::string s = std::string(&buf[0]);
  if (s == "0.000") {
    return "0";
  }
  return s;
}

std::string CountEstimateToString(float count_estimate) {
  // We clip the count estimate to zero.
  double x = std::max(0.0f, count_estimate);
  return FloatToString(x);
}

std::string StdErrToString(float std_err) {
  // It doesn't make sense for the errors to be negative.
  double x = std::max(0.0f, std_err);
  return FloatToString(x);
}

}  // namespace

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
  size_t num_columns;
  auto status =
      AppendCSVHeaderRow(report_config, metadata, &num_columns, &stream);
  if (!status.ok()) {
    return status;
  }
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
    size_t* num_columns_out, std::ostringstream* stream) {
  switch (metadata.report_type()) {
    case HISTOGRAM:
      return AppendCSVHistogramHeaderRow(report_config, metadata,
                                         num_columns_out, stream);
      break;

    case JOINT:
      return AppendCSVJointHeaderRow(report_config, metadata, num_columns_out,
                                     stream);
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
    size_t* num_columns_out, std::ostringstream* stream) {
  if (metadata.variable_indices_size() != 1) {
    std::ostringstream error_stream;
    error_stream << "Histogram reports always analyze exactly one variable but "
                    "metadata.variable_indices_size()="
                 << metadata.variable_indices_size();
    std::string message = error_stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }
  auto status =
      AppendCSVHeaderRowVariableNames(report_config, metadata, stream);
  if (!status.ok()) {
    return status;
  }

  // Append the "count" column header.
  (*stream) << ","
            << "count";

  // Append the "err" column header.
  (*stream) << ","
            << "err" << std::endl;
  *num_columns_out = 3u;
  return grpc::Status::OK;
}

grpc::Status ReportExporter::AppendCSVJointHeaderRow(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    size_t* num_columns_out, std::ostringstream* stream) {
  return grpc::Status(grpc::UNIMPLEMENTED,
                      "Joint reports are not implemented.");
}

grpc::Status ReportExporter::AppendCSVHeaderRowVariableNames(
    const ReportConfig& report_config, const ReportMetadataLite& metadata,
    std::ostringstream* stream) {
  CHECK(stream);
  bool first_column = true;
  for (int index : metadata.variable_indices()) {
    if (first_column) {
      first_column = false;
    } else {
      (*stream) << ",";
    }
    if (index >= report_config.variable_size() || index < 0) {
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
  if (num_columns != 3) {
    std::ostringstream error_stream;
    error_stream
        << "Histogram reports always contain exactly 3 columns but num_columns="
        << num_columns;
    std::string message = error_stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }
  if (ShouldSkipRow(report_row)) {
    return grpc::Status::OK;
  }
  if (!report_row.label().empty()) {
    (*stream) << report_row.label();
  } else {
    (*stream) << ValueToString(report_row.value());
  }
  (*stream) << "," << CountEstimateToString(report_row.count_estimate());
  (*stream) << "," << StdErrToString(report_row.std_error()) << std::endl;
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
