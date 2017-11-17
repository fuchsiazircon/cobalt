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
#include "util/gcs/gcs_util.h"

namespace cobalt {
namespace analyzer {

class GcsUploadInterface {
 public:
  virtual ~GcsUploadInterface() = default;
  virtual grpc::Status UploadToGCS(const std::string& bucket,
                                   const std::string& path,
                                   const std::string& mime_type,
                                   const std::string& serialized_report) = 0;
};

class GcsUploader : public GcsUploadInterface {
 public:
  virtual ~GcsUploader() = default;

  grpc::Status UploadToGCS(const std::string& bucket, const std::string& path,
                           const std::string& mime_type,
                           const std::string& serialized_report) override;

 private:
  grpc::Status PingBucket(const std::string& bucket);

  std::unique_ptr<util::gcs::GcsUtil> gcs_util_;
};

class ReportExporter {
 public:
  explicit ReportExporter(std::unique_ptr<GcsUploadInterface> uploader);

  grpc::Status ExportReport(const ReportConfig& report_config,
                            const ReportMetadataLite& metadata,
                            const std::vector<ReportRow>& report_rows);

 private:
  friend class ReportExporterTest;

  std::unique_ptr<GcsUploadInterface> uploader_;

  grpc::Status ExportReportOnce(const ReportConfig& report_config,
                                const ReportMetadataLite& metadata,
                                const ReportExportConfig& export_config,
                                const std::vector<ReportRow>& report_rows);

  grpc::Status ExportReportToGCS(const GCSExportLocation& location,
                                 const ReportMetadataLite& metadata,
                                 const std::string& mime_type,
                                 const std::string& serialized_report);
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_EXPORTER_H_
