// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/raw_dump_reports.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/store/data_store.h"
#include "analyzer/store/memory_store.h"
#include "encoder/client_secret.h"
#include "encoder/encoder.h"
#include "encoder/project_context.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

using config::AnalyzerConfig;
using store::DataStore;
using store::MemoryStore;
using store::Status;

namespace {

const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;
const uint32_t kMetricId = 1;
const uint32_t kDayIndex = 123456;

const char kPart1Name[] = "Part1";
const char kPart2Name[] = "Part2";
const char kPart3Name[] = "Part3";
const char kPart4Name[] = "Part4";
const char* kPartNames[] = {kPart1Name, kPart2Name, kPart3Name, kPart4Name};
std::string PartName(int part_num) {
  CHECK(1 <= part_num && part_num <= 4) << part_num;
  return kPartNames[part_num - 1];
}

const char kCobaltConfigText[] = R"(
encoding_configs {
  customer_id: 1
  project_id: 1
  id: 1
  no_op_encoding {
  }
}

metric_configs {
  customer_id: 1
  project_id: 1
  id: 1
  time_zone_policy: UTC
  parts {
    key: "Part1"
    value {
      data_type: STRING
    }
  }
  parts {
    key: "Part2"
    value {
      data_type: INT
    }
  }
  parts {
    key: "Part3"
    value {
      data_type: DOUBLE
    }
  }
  parts {
    key: "Part4"
    value {
      data_type: INDEX
    }
  }
}

)";

void AddUnencodedValuePart(std::string part_name, size_t index,
                           MetricPart::DataType data_type,
                           Observation* observation) {
  auto value = (*observation->mutable_parts())[part_name]
                   .mutable_unencoded()
                   ->mutable_unencoded_value();
  switch (data_type) {
    case MetricPart::STRING: {
      value->mutable_string_value()->assign(std::to_string(index));
      break;
    }
    case MetricPart::INT: {
      value->set_int_value(index);
      break;
    }
    case MetricPart::DOUBLE: {
      value->set_double_value(index);
      break;
    }
    case MetricPart::INDEX: {
      value->set_index_value(index);
      break;
    }
    default: { CHECK(false); }
  }
}

enum MakeObservationFault {
  kNoFault = 0,
  kMissingPart2 = 1,
  kWrongTypeForPart2 = 2
};

Observation MakeObservationWithFault(size_t index, MakeObservationFault fault) {
  Observation observation;
  AddUnencodedValuePart(kPart1Name, index, MetricPart::STRING, &observation);
  switch (fault) {
    case kNoFault:
      AddUnencodedValuePart(kPart2Name, index, MetricPart::INT, &observation);
      break;

    case kMissingPart2:
      break;

    case kWrongTypeForPart2:
      AddUnencodedValuePart(kPart2Name, index, MetricPart::STRING,
                            &observation);
      break;
  }
  AddUnencodedValuePart(kPart3Name, index, MetricPart::DOUBLE, &observation);
  AddUnencodedValuePart(kPart4Name, index, MetricPart::INDEX, &observation);
  return observation;
}

std::string AsString(int part_num, const ValuePart& value) {
  std::ostringstream stream;
  switch (part_num) {
    case 1:
      EXPECT_EQ(ValuePart::kStringValue, value.data_case());
      return value.string_value();
    case 2:
      EXPECT_EQ(ValuePart::kIntValue, value.data_case());
      stream << value.int_value();
      break;
    case 3:
      EXPECT_EQ(ValuePart::kDoubleValue, value.data_case());
      stream << value.double_value();
      break;
    case 4:
      EXPECT_EQ(ValuePart::kIndexValue, value.data_case());
      stream << value.index_value();
      break;
    default:
      CHECK(false) << part_num;
  }
  return stream.str();
}

void CheckRow(const ReportRow* row, std::vector<int> part_nums) {
  ASSERT_NE(nullptr, row);
  ASSERT_EQ(ReportRow::kRawDump, row->row_type_case());
  int expected_num_parts = static_cast<int>(part_nums.size());
  ASSERT_EQ(expected_num_parts, row->raw_dump().values_size());
  std::string value_as_string =
      AsString(part_nums[0], row->raw_dump().values(0));
  for (int i = 1; i < expected_num_parts; i++) {
    EXPECT_EQ(value_as_string,
              AsString(part_nums[i], row->raw_dump().values(i)));
  }
}

}  // namespace

class RawDumpReportRowIteratorTest : public testing::Test {
 protected:
  void SetUp() {
    data_store_.reset(new MemoryStore());
    observation_store_.reset(new store::ObservationStore(data_store_));
    ASSERT_EQ(store::kOK, data_store_->DeleteAllRows(DataStore::kObservations));

    analyzer_config_ =
        AnalyzerConfig::CreateFromCobaltConfigProtoText(kCobaltConfigText);
    const Metric* metric =
        analyzer_config_->Metric(kCustomerId, kProjectId, kMetricId);
    ASSERT_NE(nullptr, metric);
  }

  void NewIterator(std::vector<int> part_nums) {
    std::vector<std::string> parts(part_nums.size());
    for (size_t i = 0; i < part_nums.size(); i++) {
      parts[i] = PartName(part_nums[i]);
    }
    iterator_.reset(new RawDumpReportRowIterator(
        kCustomerId, kProjectId, kMetricId, kDayIndex, kDayIndex, parts, false,
        "report_id_string", observation_store_, analyzer_config_));
  }

  void AddObservationsWithFault(size_t num_observations,
                                MakeObservationFault fault) {
    std::vector<Observation> observations;
    for (size_t i = 0; i < num_observations; i++) {
      observations.emplace_back(MakeObservationWithFault(i, fault));
    }
    ObservationMetadata metadata;
    metadata.set_customer_id(kCustomerId);
    metadata.set_project_id(kProjectId);
    metadata.set_metric_id(kMetricId);
    metadata.set_day_index(kDayIndex);
    EXPECT_EQ(store::kOK,
              observation_store_->AddObservationBatch(metadata, observations));
  }

  void DoIteratorTestOnce(size_t num_observations, std::vector<int> part_nums,
                          MakeObservationFault fault) {
    const ReportRow* next_row;
    size_t row_num = 0;
    bool has_more_rows = false;
    do {
      auto status = iterator_->HasMoreRows(&has_more_rows);
      ASSERT_TRUE(status.ok())
          << status.error_message() << "(" << status.error_code() << ")";
      if (has_more_rows) {
        status = iterator_->NextRow(&next_row);
        ASSERT_TRUE(status.ok())
            << status.error_message() << "(" << status.error_code() << ")";
        CheckRow(next_row, part_nums);
        row_num++;
      }
    } while (has_more_rows);
    size_t expected_num_rows = num_observations;
    if (fault != kNoFault &&
        std::find(part_nums.begin(), part_nums.end(), 2) != part_nums.end()) {
      expected_num_rows = 0;
    }
    EXPECT_EQ(expected_num_rows, row_num);
  }

  void DoIteratorTest(size_t num_observations, std::vector<int> part_nums,
                      MakeObservationFault fault) {
    AddObservationsWithFault(num_observations, fault);
    NewIterator(part_nums);
    DoIteratorTestOnce(num_observations, part_nums, fault);
    auto status = iterator_->Reset();
    ASSERT_TRUE(status.ok())
        << status.error_message() << "(" << status.error_code() << ")";
    DoIteratorTestOnce(num_observations, part_nums, fault);
  }

  std::shared_ptr<MemoryStore> data_store_;
  std::shared_ptr<store::ObservationStore> observation_store_;
  std::shared_ptr<config::AnalyzerConfig> analyzer_config_;
  std::unique_ptr<RawDumpReportRowIterator> iterator_;
};  // namespace analyzer

TEST_F(RawDumpReportRowIteratorTest, NoFault0Rows) {
  DoIteratorTest(0, {3, 1}, kNoFault);
}
TEST_F(RawDumpReportRowIteratorTest, NoFault1Row) {
  DoIteratorTest(1, {3, 1}, kNoFault);
}
TEST_F(RawDumpReportRowIteratorTest, NoFault999Rows) {
  DoIteratorTest(999, {3}, kNoFault);
}
TEST_F(RawDumpReportRowIteratorTest, NoFault1000Rows) {
  DoIteratorTest(1000, {2, 4}, kNoFault);
}
TEST_F(RawDumpReportRowIteratorTest, NoFault1001Rows) {
  DoIteratorTest(1001, {1, 4, 2, 3}, kNoFault);
}
TEST_F(RawDumpReportRowIteratorTest, NoFault2001Rows) {
  DoIteratorTest(2001, {2, 1, 3}, kNoFault);
}

TEST_F(RawDumpReportRowIteratorTest, MissingUnusedPart10Rows) {
  DoIteratorTest(10, {3, 1}, kMissingPart2);
}

TEST_F(RawDumpReportRowIteratorTest, MissingUsedPart10Rows) {
  DoIteratorTest(10, {2, 1}, kMissingPart2);
}

}  // namespace analyzer
}  // namespace cobalt
