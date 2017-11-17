// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_exporter.h"

#include <memory>
#include <sstream>

#include "config/report_config.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

using config::ReportRegistry;

namespace {

const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;

const char* kBucketNameToken = "<***BUCKET NAME***>";
const char* kReportConfigText = R"(
element {
  customer_id: 1
  project_id: 1
  id: 1
  metric_id: 1
  variable {
    metric_part: "Fruit"
  }
  variable {
    metric_part: "City"
  }
  export_configs {
    csv {}
    gcs {
      bucket: "<***BUCKET NAME***>"
      folder_path: "report_exporter_test/fruit_counts"
    }
  }
}

element {
  customer_id: 1
  project_id: 1
  id: 2
  metric_id: 1
  # This export_config is invalid.
  export_configs {
  }
}
)";

std::string ReportConfigText(const std::string& bucket_name) {
  std::string report_config_text(kReportConfigText);
  size_t index = report_config_text.find(kBucketNameToken);
  return report_config_text.replace(index, std::strlen(kBucketNameToken),
                                    bucket_name);
}

ReportMetadataLite BuildHistogramMetadata(uint32_t variable_index,
                                          const std::string& export_name) {
  ReportMetadataLite metadata;
  metadata.set_report_type(ReportType::HISTOGRAM);
  metadata.add_variable_indices(variable_index);
  metadata.set_export_name(export_name);
  return metadata;
}

void AddFloatValues(float count_estimate, float std_error,
                    HistogramReportRow* row) {
  row->set_count_estimate(count_estimate);
  row->set_std_error(std_error);
}

ReportRow HistogramReportStringValueRow(const std::string& value,
                                        float count_estimate, float std_error) {
  ReportRow report_row;
  HistogramReportRow* row = report_row.mutable_histogram();
  row->mutable_value()->set_string_value(value);
  AddFloatValues(count_estimate, std_error, row);
  return report_row;
}

struct FakeGcsUploader : public GcsUploadInterface {
  grpc::Status UploadToGCS(const std::string& bucket, const std::string& path,
                           const std::string& mime_type,
                           const std::string& serialized_report) override {
    this->upload_was_invoked = true;
    this->bucket = bucket;
    this->path = path;
    this->mime_type = mime_type;
    this->serialized_report = serialized_report;
    return grpc::Status::OK;
  }

  bool upload_was_invoked = false;
  std::string bucket;
  std::string path;
  std::string mime_type;
  std::string serialized_report;
};

}  // namespace

class ReportExporterTest : public ::testing::Test {
 public:
  void Init(std::string bucket_name) {
    // Parse the report config string
    auto report_parse_result =
        ReportRegistry::FromString(ReportConfigText(bucket_name), nullptr);
    EXPECT_EQ(config::kOK, report_parse_result.second);
    report_registry_.reset((report_parse_result.first.release()));
    fake_uploader_.reset(new FakeGcsUploader());
  }

 protected:
  std::shared_ptr<ReportRegistry> report_registry_;
  std::shared_ptr<FakeGcsUploader> fake_uploader_;
};

TEST_F(ReportExporterTest, SuccessfulSerializationAndUpload) {
  const std::string kBucketName = "my_bucket_name";
  Init(kBucketName);

  // Instantiate a ReportExporter using a fake uploader.
  ReportExporter report_exporter(fake_uploader_);

  const auto* report_config = report_registry_->Get(kCustomerId, kProjectId, 1);
  CHECK(report_config);
  auto metadata = BuildHistogramMetadata(0, "fruit_counts_20171117");
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportStringValueRow("apple", 10, 0));
  report_rows.push_back(HistogramReportStringValueRow("banana", 15, 0.1));
  report_rows.push_back(HistogramReportStringValueRow("cantaloup", 7.1, 0));
  auto status =
      report_exporter.ExportReport(*report_config, metadata, report_rows);
  EXPECT_TRUE(status.ok()) << status.error_message();
  const char* kExpectedCSV = R"(Fruit,count,err
apple,10.000,0
banana,15.000,0.100
cantaloup,7.100,0
)";
  EXPECT_TRUE(fake_uploader_->upload_was_invoked);
  EXPECT_EQ(kBucketName, fake_uploader_->bucket);
  EXPECT_EQ("report_exporter_test/fruit_counts/fruit_counts_20171117",
            fake_uploader_->path);
  EXPECT_EQ("text/csv", fake_uploader_->mime_type);
  EXPECT_EQ(kExpectedCSV, fake_uploader_->serialized_report);
}

TEST_F(ReportExporterTest, InvalidReportConfig) {
  const std::string kBucketName = "my_bucket_name";
  Init(kBucketName);

  // Instantiate a ReportExporter using a fake uploader.
  ReportExporter report_exporter(fake_uploader_);

  const auto* report_config = report_registry_->Get(kCustomerId, kProjectId, 2);
  CHECK(report_config);
  auto metadata = BuildHistogramMetadata(0, "fruit_counts_20171117");
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportStringValueRow("apple", 10, 0));
  report_rows.push_back(HistogramReportStringValueRow("banana", 15, 0.1));
  report_rows.push_back(HistogramReportStringValueRow("cantaloup", 7.1, 0));
  auto status =
      report_exporter.ExportReport(*report_config, metadata, report_rows);
  EXPECT_EQ(grpc::INVALID_ARGUMENT, status.error_code());
  EXPECT_FALSE(fake_uploader_->upload_was_invoked);
}

TEST_F(ReportExporterTest, RealUploadToGCS) {
  const std::string kBucketName = "rudominer-cobalt-test-1";
  Init(kBucketName);

  setenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH",
         "/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem", 1);
  setenv("GOOGLE_APPLICATION_CREDENTIALS",
         "/home/rudominer/Desktop/fuchsia-cobalt-testing-d55ad4adb472.json", 1);

  // Instantiate a ReportExporter using a non-mock GcsUploader.
  ReportExporter report_exporter(
      std::shared_ptr<GcsUploadInterface>(new GcsUploader()));

  const auto* report_config = report_registry_->Get(kCustomerId, kProjectId, 1);
  CHECK(report_config);
  auto metadata = BuildHistogramMetadata(0, "fruit_counts_20171117");
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportStringValueRow("apple", 10, 0));
  report_rows.push_back(HistogramReportStringValueRow("banana", 15, 0.1));
  report_rows.push_back(HistogramReportStringValueRow("cantaloup", 7.1, 0));
  auto status =
      report_exporter.ExportReport(*report_config, metadata, report_rows);
  EXPECT_TRUE(status.ok()) << status.error_message();
}

}  // namespace analyzer
}  // namespace cobalt
