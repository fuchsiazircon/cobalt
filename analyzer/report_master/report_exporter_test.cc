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
      bucket: "rudominer-cobalt-test-1"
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

}  // namespace

class ReportExporterTest : public ::testing::Test {
 public:
  void SetUp() {
    // Parse the report config string
    auto report_parse_result =
        ReportRegistry::FromString(kReportConfigText, nullptr);
    EXPECT_EQ(config::kOK, report_parse_result.second);
    report_registry_.reset((report_parse_result.first.release()));
  }

 protected:
  std::shared_ptr<ReportRegistry> report_registry_;
};

TEST_F(ReportExporterTest, RealUploadToGCS) {
  // Instantiate a ReportExporter using a non-mock GcsUploader.
  ReportExporter report_exporter(
      std::unique_ptr<GcsUploadInterface>(new GcsUploader()));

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
