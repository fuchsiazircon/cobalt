// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_exporter.h"

#include <memory>

namespace cobalt {
namespace analyzer {

ReportExporter::ReportExporter() {}

grpc::Status ReportExporter::ExportHistogramReport(
    const ReportConfig& report_config, const std::string& export_name,
    const std::vector<ReportRow>& report_rows) {
  return grpc::Status::OK;
}

}  // namespace analyzer
}  // namespace cobalt
