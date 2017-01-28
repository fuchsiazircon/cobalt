// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "analyzer/encoding_mixer.h"

#include <string>
#include <utility>

#include "./observation.pb.h"
#include "encoder/client_secret.h"
#include "encoder/encoder.h"
#include "encoder/project_context.h"
#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

using config::EncodingRegistry;
using config::MetricRegistry;
using encoder::ClientSecret;
using encoder::Encoder;
using encoder::ProjectContext;

namespace {

const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;
const uint32_t kMetricId = 1;
const uint32_t kForculusEncodingConfigId = 1;
const uint32_t kBasicRapporEncodingConfigId = 2;
const char kPartName1[] = "Part1";
const char kPartName2[] = "Part2";
const size_t kForculusThreshold = 20;

// This unix timestamp corresponds to Friday Dec 2, 2016 in UTC
const time_t kSomeTimestamp = 1480647356;
// This is the day index for Friday Dec 2, 2016
const uint32_t kDayIndex = 17137;

const char* kMetricConfigText = R"(
# Metric 1 has two string parts.
element {
  customer_id: 1
  project_id: 1
  id: 1
  time_zone_policy: UTC
  parts {
    key: "Part1"
    value {
    }
  }
  parts {
    key: "Part2"
    value {
    }
  }
}

)";

const char* kEncodingConfigText = R"(
# EncodingConfig 1 is Forculus.
element {
  customer_id: 1
  project_id: 1
  id: 1
  forculus {
    threshold: 20
  }
}

# EncodingConfig 2 is Basic RAPPOR.
element {
  customer_id: 1
  project_id: 1
  id: 2
  basic_rappor {
    prob_0_becomes_1: 0.25
    prob_1_stays_1: 0.75
    string_categories: {
      category: "Apple"
      category: "Banana"
      category: "Cantaloupe"
    }
  }
}

)";

}  // namespace

class EncodingMixerTest : public ::testing::Test {
 protected:
  void SetUpForSlice(int slice_index) {
    report_id_.set_customer_id(kCustomerId);
    report_id_.set_project_id(kProjectId);
    report_id_.set_report_config_id(1);
    report_id_.set_variable_slice((VariableSlice)slice_index);

    // Parse the metric config string
    auto metric_parse_result =
        MetricRegistry::FromString(kMetricConfigText, nullptr);
    EXPECT_EQ(config::kOK, metric_parse_result.second);
    std::shared_ptr<MetricRegistry> metric_registry(
        metric_parse_result.first.release());

    // Parse the encoding config string
    auto encoding_parse_result =
        EncodingRegistry::FromString(kEncodingConfigText, nullptr);
    EXPECT_EQ(config::kOK, encoding_parse_result.second);
    encoding_configs_.reset(encoding_parse_result.first.release());

    project_.reset(new ProjectContext(kCustomerId, kProjectId, metric_registry,
                                      encoding_configs_));

    encoding_mixer_.reset(new EncodingMixer(report_id_, encoding_configs_));
  }

  ObservationPart MakeObservationPart(std::string value,
                                      uint32_t encoding_config_id,
                                      std::string part_name) {
    // Construct a new Encoder with a new client secret.
    Encoder encoder(project_, ClientSecret::GenerateNewSecret());
    // Set a static current time so we know we have a static day_index.
    encoder.set_current_time(kSomeTimestamp);

    // Encode an observation.
    Encoder::Result result =
        encoder.EncodeString(kMetricId, encoding_config_id, value);
    EXPECT_EQ(Encoder::kOK, result.status);
    EXPECT_TRUE(result.observation.get() != nullptr);
    EXPECT_EQ(1, result.observation->parts_size());
    return result.observation->parts().at(part_name);
  }

  bool MakeAndProcessObservationPart(std::string value,
                                     uint32_t encoding_config_id,
                                     std::string part_name) {
    return encoding_mixer_->ProcessObservationPart(
        kDayIndex, MakeObservationPart(value, encoding_config_id, part_name));
  }

  ReportId report_id_;
  std::shared_ptr<config::EncodingRegistry> encoding_configs_;
  std::shared_ptr<ProjectContext> project_;
  std::unique_ptr<EncodingMixer> encoding_mixer_;
};

TEST_F(EncodingMixerTest, Forculus) {
  SetUpForSlice(0);
  // Add the word "hello" 20 times.
  for (int i = 0; i < kForculusThreshold; i++) {
    EXPECT_TRUE(MakeAndProcessObservationPart(
        "hello", kForculusEncodingConfigId, kPartName1));
  }
  // Add the word "goodbye" 19 times.
  for (int i = 0; i < kForculusThreshold - 1; i++) {
    EXPECT_TRUE(MakeAndProcessObservationPart(
        "goodbye", kForculusEncodingConfigId, kPartName1));
  }
  // Add the word "peace" 21 times.
  for (int i = 0; i < kForculusThreshold + 1; i++) {
    EXPECT_TRUE(MakeAndProcessObservationPart(
        "peace", kForculusEncodingConfigId, kPartName1));
  }

  // Perform the analysis.
  std::vector<ReportRow> report_rows;
  EXPECT_TRUE(encoding_mixer_->PerformAnalysis(&report_rows).ok());

  // Check the results.
  EXPECT_EQ(2, report_rows.size());
  for (const auto& report_row : report_rows) {
    EXPECT_EQ(0, report_row.std_error());
    EXPECT_FALSE(report_row.has_value2());
    EXPECT_TRUE(report_row.has_value());
    EXPECT_EQ(ValuePart::kStringValue, report_row.value().data_case());
    std::string string_value = report_row.value().string_value();
    int count_estimate = report_row.count_estimate();
    switch (count_estimate) {
      case 20:
        EXPECT_EQ("hello", string_value);
        break;
      case 21:
        EXPECT_EQ("peace", string_value);
        break;
      default:
        FAIL();
    }
  }
}

}  // namespace analyzer
}  // namespace cobalt

int main(int argc, char** argv) {
  google::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
