// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_stream.h"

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
const uint32_t kReportConfigId = 1;
const uint32_t kSomeDayIndex = 123456;

const char* kReportConfigText = R"(
element {
  customer_id: 1
  project_id: 1
  id: 1
  metric_id: 1
  variable {
    metric_part: "Rating"
  }
  export_configs {
    csv {}
  }
}

)";

ReportMetadataLite BuildHistogramMetadata() {
  ReportMetadataLite metadata;
  metadata.set_report_type(ReportType::HISTOGRAM);
  metadata.add_variable_indices(0);
  metadata.set_first_day_index(kSomeDayIndex);
  metadata.set_last_day_index(kSomeDayIndex);
  return metadata;
}

ReportRow HistogramReportIntValueRow(int value) {
  ReportRow report_row;
  HistogramReportRow* row = report_row.mutable_histogram();
  row->mutable_value()->set_int_value(value);
  return report_row;
}

struct FakeReportRowIterator : public ReportRowIterator {
  size_t num_success_first;
  ReportRow first_report_row;
  grpc::Status middle_status;
  size_t num_success_second;
  ReportRow second_report_row;

  grpc::Status Reset() override {
    index_ = 0;
    return grpc::Status::OK;
  }

  grpc::Status NextRow(const ReportRow** row) override {
    index_++;
    if (index_ <= num_success_first) {
      *row = &first_report_row;
      return grpc::Status::OK;
    } else if (index_ == num_success_first + 1) {
      *row = &first_report_row;
      return middle_status;
    } else if (index_ <= num_success_first + num_success_second + 1) {
      *row = &second_report_row;
      return grpc::Status::OK;
    } else {
      return grpc::Status(grpc::NOT_FOUND, "EOF");
    }
  }

  bool HasMoreRows() override {
    return (index_ < num_success_first + num_success_second + 1);
  }

 private:
  size_t index_ = 0;
};

}  // namespace

class ReportStreamTest : public ::testing::Test {
 public:
  void SetUp() {
    // Parse the report config string
    auto report_parse_result =
        ReportRegistry::FromString(kReportConfigText, nullptr);
    EXPECT_EQ(config::kOK, report_parse_result.second);
    report_registry_.reset((report_parse_result.first.release()));
  }

  void DoStreamTestWithBufferSize(ReportRowIterator* row_iterator,
                                  const std::string expected_mime_type,
                                  const std::string& expected_serialization,
                                  grpc::StatusCode expected_start_status,
                                  grpc::StatusCode expected_end_status,
                                  size_t buffer_size) {
    // Construct a ReportSerializer.
    auto metadata = BuildHistogramMetadata();
    auto report_config =
        report_registry_->Get(kCustomerId, kProjectId, kReportConfigId);
    ReportSerializer serializer(report_config, &metadata,
                                &(report_config->export_configs(0)));

    // Construct a ReportStream wrapping |serializer| and |row_iterator| that
    //  uses the given |buffer_size|.
    ReportStream report_stream(&serializer, row_iterator, buffer_size);

    // Invoke Start() and check the MIME type.
    auto status = report_stream.Start();
    EXPECT_EQ(expected_start_status, status.error_code())
        << status.error_message() << " ";
    EXPECT_EQ(expected_mime_type, report_stream.mime_type());

    // Read the entire serialized report from the ReportStream into a string.
    std::string serialized_report(std::istreambuf_iterator<char>(report_stream),
                                  {});

    // Check the serialized report.
    EXPECT_EQ(expected_serialization.size(), serialized_report.size());
    EXPECT_EQ(expected_serialization, serialized_report);

    // Make sure the report stream is OK.
    status = report_stream.status();
    EXPECT_EQ(expected_end_status, status.error_code())
        << status.error_message() << " ";
  }

  void DoStreamTest(ReportRowIterator* row_iterator,
                    const std::string expected_mime_type,
                    const std::string& expected_serialization,
                    grpc::StatusCode expected_start_status,
                    grpc::StatusCode expected_end_status) {
    DoStreamTestWithBufferSize(row_iterator, expected_mime_type,
                               expected_serialization, expected_start_status,
                               expected_end_status, 1);
    row_iterator->Reset();
    DoStreamTestWithBufferSize(row_iterator, expected_mime_type,
                               expected_serialization, expected_start_status,
                               expected_end_status, 10);
    row_iterator->Reset();
    DoStreamTestWithBufferSize(row_iterator, expected_mime_type,
                               expected_serialization, expected_start_status,
                               expected_end_status, 20);
    row_iterator->Reset();
    DoStreamTestWithBufferSize(row_iterator, expected_mime_type,
                               expected_serialization, expected_start_status,
                               expected_end_status, 1024 * 1024);
  }

 private:
  std::shared_ptr<ReportRegistry> report_registry_;
};

TEST_F(ReportStreamTest, NoRows) {
  std::vector<ReportRow> report_rows;
  ReportRowVectorIterator row_iterator(&report_rows);
  const char* kExpectedCSV = R"(date,Rating,count,err
)";
  DoStreamTest(&row_iterator, "text/csv", kExpectedCSV, grpc::OK, grpc::OK);
}

TEST_F(ReportStreamTest, SomeRows) {
  std::vector<ReportRow> report_rows;
  for (int i = 0; i < 20; i++) {
    report_rows.push_back(HistogramReportIntValueRow(i));
  }
  ReportRowVectorIterator row_iterator(&report_rows);
  const char* kExpectedCSV = R"(date,Rating,count,err
2035-10-22,0,0,0
2035-10-22,1,0,0
2035-10-22,2,0,0
2035-10-22,3,0,0
2035-10-22,4,0,0
2035-10-22,5,0,0
2035-10-22,6,0,0
2035-10-22,7,0,0
2035-10-22,8,0,0
2035-10-22,9,0,0
2035-10-22,10,0,0
2035-10-22,11,0,0
2035-10-22,12,0,0
2035-10-22,13,0,0
2035-10-22,14,0,0
2035-10-22,15,0,0
2035-10-22,16,0,0
2035-10-22,17,0,0
2035-10-22,18,0,0
2035-10-22,19,0,0
)";
  DoStreamTest(&row_iterator, "text/csv", kExpectedCSV, grpc::OK, grpc::OK);
}

TEST_F(ReportStreamTest, ManyRows) {
  FakeReportRowIterator fake_iterator;
  fake_iterator.num_success_first = 1000;
  fake_iterator.first_report_row = HistogramReportIntValueRow(1);
  fake_iterator.middle_status = grpc::Status::OK;
  fake_iterator.num_success_second = 1000;
  fake_iterator.second_report_row = HistogramReportIntValueRow(2);
  std::ostringstream expected_stream;
  expected_stream << "date,Rating,count,err\n";
  for (int i = 0; i <= 1000; i++) {
    expected_stream << "2035-10-22,1,0,0\n";
  }
  for (int i = 0; i < 1000; i++) {
    expected_stream << "2035-10-22,2,0,0\n";
  }
  DoStreamTest(&fake_iterator, "text/csv", expected_stream.str(), grpc::OK,
               grpc::OK);
}

TEST_F(ReportStreamTest, MiddleError) {
  FakeReportRowIterator fake_iterator;
  fake_iterator.num_success_first = 1000;
  fake_iterator.first_report_row = HistogramReportIntValueRow(1);
  fake_iterator.middle_status =
      grpc::Status(grpc::DEADLINE_EXCEEDED, "Timeout");
  fake_iterator.num_success_second = 1000;
  fake_iterator.second_report_row = HistogramReportIntValueRow(2);
  std::ostringstream expected_stream;
  expected_stream << "date,Rating,count,err\n";
  for (int i = 0; i < 1000; i++) {
    expected_stream << "2035-10-22,1,0,0\n";
  }
  std::string expected_serialization = expected_stream.str();

  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::OK, grpc::DEADLINE_EXCEEDED, 1024);

  fake_iterator.Reset();
  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::DEADLINE_EXCEEDED, grpc::DEADLINE_EXCEEDED,
                             1024 * 1024);
}

TEST_F(ReportStreamTest, BadSecondRowType) {
  FakeReportRowIterator fake_iterator;
  fake_iterator.num_success_first = 1000;
  fake_iterator.first_report_row = HistogramReportIntValueRow(1);
  fake_iterator.middle_status = grpc::Status::OK;
  fake_iterator.num_success_second = 1000;
  fake_iterator.second_report_row = ReportRow();
  std::ostringstream expected_stream;
  expected_stream << "date,Rating,count,err\n";
  for (int i = 0; i <= 1000; i++) {
    expected_stream << "2035-10-22,1,0,0\n";
  }
  std::string expected_serialization = expected_stream.str();

  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::OK, grpc::INTERNAL, 1024);

  fake_iterator.Reset();
  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::INTERNAL, grpc::INTERNAL, 1024 * 1024);
}

TEST_F(ReportStreamTest, BadFirstRowType) {
  FakeReportRowIterator fake_iterator;
  fake_iterator.num_success_first = 1000;
  fake_iterator.first_report_row = ReportRow();
  fake_iterator.middle_status = grpc::Status::OK;
  fake_iterator.num_success_second = 1000;
  fake_iterator.second_report_row = HistogramReportIntValueRow(2);
  std::ostringstream expected_stream;
  expected_stream << "date,Rating,count,err\n";
  std::string expected_serialization = expected_stream.str();

  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::INTERNAL, grpc::INTERNAL, 1024);

  fake_iterator.Reset();
  DoStreamTestWithBufferSize(&fake_iterator, "text/csv", expected_serialization,
                             grpc::INTERNAL, grpc::INTERNAL, 1024 * 1024);
}

}  // namespace analyzer
}  // namespace cobalt
