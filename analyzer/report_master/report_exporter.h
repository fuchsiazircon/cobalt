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
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class ReportExporter {
 public:
  ReportExporter();

  grpc::Status ExportHistogramReport(const ReportConfig& report_config,
                                     const std::string& export_name,
                                     const std::vector<ReportRow>& report_rows);
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_EXPORTER_H_
