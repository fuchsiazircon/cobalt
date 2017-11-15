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
}

element {
  customer_id: 1
  project_id: 1
  id: 2
  metric_id: 2
  variable {
    metric_part: "Events"
    index_labels {
      labels {
         key: 0
         value: "Event A"
      }
      labels {
         key: 1
         value: "Event B"
      }
      labels {
         key: 3
         value: "Event D"
      }
    }
  }
}

)";

ReportMetadataLite BuildMetadata(std::string export_name) {
  ReportMetadataLite metadata;
  metadata.set_report_type(ReportType::HISTOGRAM);
  metadata.set_export_name(export_name);
  metadata.add_variable_indices(0);
  return metadata;
}

void AddFloatValues(float count_estimate, float std_error,
                    HistogramReportRow* row) {
  row->set_count_estimate(count_estimate);
  row->set_std_error(std_error);
}

ReportRow HistogramReportIntValueRow(int value, float count_estimate,
                                     float std_error) {
  ReportRow report_row;
  HistogramReportRow* row = report_row.mutable_histogram();
  row->mutable_value()->set_int_value(value);
  AddFloatValues(count_estimate, std_error, row);
  return report_row;
}

ReportRow HistogramReportStringValueRow(const std::string& value,
                                        float count_estimate, float std_error) {
  ReportRow report_row;
  HistogramReportRow* row = report_row.mutable_histogram();
  row->mutable_value()->set_string_value(value);
  AddFloatValues(count_estimate, std_error, row);
  return report_row;
}

ReportRow HistogramReportBlobValueRow(const std::string& value,
                                      float count_estimate, float std_error) {
  ReportRow report_row;
  HistogramReportRow* row = report_row.mutable_histogram();
  row->mutable_value()->set_blob_value(value);
  AddFloatValues(count_estimate, std_error, row);
  return report_row;
}

}  // namespace

class ReportExporterTest : public ::testing::Test {
 public:
  ReportExporterTest() : report_exporter_(new ReportExporter()) {}

  void SetUp() {
    // Parse the report config string
    auto report_parse_result =
        ReportRegistry::FromString(kReportConfigText, nullptr);
    EXPECT_EQ(config::kOK, report_parse_result.second);
    report_registry_.reset((report_parse_result.first.release()));
  }

  grpc::Status SerializeReportToCSV(uint32_t report_config_id,
                                    const std::vector<ReportRow>& report_rows,
                                    std::string* serialized_report_out,
                                    std::string* mime_type_out) {
    const auto* report_config =
        report_registry_->Get(kCustomerId, kProjectId, report_config_id);
    CHECK(report_config);
    auto metadata = BuildMetadata("export_name");
    return SerializeReportToCSV(*report_config, metadata, report_rows,
                                serialized_report_out, mime_type_out);
  }

  void DoSerializeHistogramReportToCSVTest(
      uint32_t report_config_id, const std::vector<ReportRow>& report_rows,
      const std::string& expected_csv) {
    std::string mime_type;
    std::string report;
    auto status = SerializeReportToCSV(report_config_id, report_rows, &report,
                                       &mime_type);
    EXPECT_TRUE(status.ok()) << status.error_message() << " ";
    EXPECT_EQ("text/csv", mime_type);
    EXPECT_EQ(expected_csv, report);
  }

 private:
  grpc::Status SerializeReportToCSV(const ReportConfig& report_config,
                                    const ReportMetadataLite& metadata,
                                    const std::vector<ReportRow>& report_rows,
                                    std::string* serialized_report_out,
                                    std::string* mime_type_out) {
    return report_exporter_->SerializeReportToCSV(
        report_config, metadata, report_rows, serialized_report_out,
        mime_type_out);
  }

  std::unique_ptr<ReportExporter> report_exporter_;
  std::shared_ptr<ReportRegistry> report_registry_;
};

// Tests the function SerializeReportToCSV in the case that the
// report is a histogram report for report_config_id=1 with
// zero rows added.
TEST_F(ReportExporterTest, SerializeHistogramReportToCSVNoRows) {
  std::vector<ReportRow> report_rows;
  const char* kExpectedCSV = R"(Fruit,count,err
)";
  DoSerializeHistogramReportToCSVTest(1, report_rows, kExpectedCSV);
}

// Tests the function SerializeReportToCSV in the case that the
// report is a histogram report for report_config_id=1 with
// rows added whose values are integers.
TEST_F(ReportExporterTest, SerializeHistogramReportToCSVIntegerRows) {
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportIntValueRow(123, 456.7, 8.0));
  report_rows.push_back(HistogramReportIntValueRow(0, 77777, 0.000001));
  report_rows.push_back(HistogramReportIntValueRow(-1001, 0.019999999, 0.01));
  const char* kExpectedCSV = R"(Fruit,count,err
123,456.700,8.000
0,77777.000,0
-1001,0.020,0.010
)";
  DoSerializeHistogramReportToCSVTest(1, report_rows, kExpectedCSV);
}

// Tests the function SerializeReportToCSV in the case that the
// report is a histogram report for report_config_id=1 with
// rows added whose values are strings.
TEST_F(ReportExporterTest, SerializeHistogramReportToCSVStringRows) {
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportStringValueRow("", 0.000001, 1.000001));
  report_rows.push_back(HistogramReportStringValueRow("apple", -7, -77777));
  report_rows.push_back(
      HistogramReportStringValueRow("banana", -7.77777, -77.0000007));
  report_rows.push_back(HistogramReportStringValueRow(
      "very long string "
      "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
      "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx",
      0.019999999, 0.01));
  const char* kExpectedCSV = R"(Fruit,count,err
,0,1.000
apple,0,0
banana,0,0
very long string xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx,0.020,0.010
)";
  DoSerializeHistogramReportToCSVTest(1, report_rows, kExpectedCSV);
}

// Tests the function SerializeReportToCSV in the case that the
// report is a histogram report for report_config_id=1 with
// rows added whose values are blobs.
TEST_F(ReportExporterTest, SerializeHistogramReportToCSVBlobRows) {
  std::vector<ReportRow> report_rows;
  report_rows.push_back(HistogramReportBlobValueRow("blob a", 100, 0.1));
  report_rows.push_back(HistogramReportBlobValueRow("blob b", 50, 0));
  const char* kExpectedCSV = R"(Fruit,count,err
<BLOB>,100.000,0.100
<BLOB>,50.000,0
)";
  DoSerializeHistogramReportToCSVTest(1, report_rows, kExpectedCSV);
}

}  // namespace analyzer
}  // namespace cobalt
