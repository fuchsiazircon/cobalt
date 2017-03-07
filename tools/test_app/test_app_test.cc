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
#import "tools/test_app/test_app.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "encoder/project_context.h"
#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

using config::EncodingRegistry;
using config::MetricRegistry;
using encoder::ProjectContext;

namespace {
const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;

const char* kMetricConfigText = R"(
# Metric one string part named url.
element {
  customer_id: 1
  project_id: 1
  id: 1
  name: "Fuchsia Popular URLs"
  description: "This is a fictional metric used for the development of Cobalt."
  time_zone_policy: LOCAL
  parts {
    key: "url"
    value {
      description: "A URL."
      data_type: STRING
    }
  }
}

# Metric 2 has one integer part named hour.
element {
  customer_id: 1
  project_id: 1
  id: 2
  name: "Fuschsia Usage by Hour"
  description: "This is a fictional metric used for the development of Cobalt."
  time_zone_policy: LOCAL
  parts {
    key: "hour"
    value {
      description: "An integer from 0 to 23 representing the hour of the day."
      data_type: INT
    }
  }
}

)";

const char* kEncodingConfigText = R"(
# EncodingConfig 1 is Forculus, 20.
element {
  customer_id: 1
  project_id: 1
  id: 1
  forculus {
    threshold: 20
    epoch_type: DAY
  }
}

# EncodingConfig 2 is Basic RAPPOR with integer categories [0, 23]
element {
  customer_id: 1
  project_id: 1
  id: 2
  basic_rappor {
    prob_0_becomes_1: 0.1
    prob_1_stays_1: 0.9
    int_range_categories: {
      first: 0
      last:  23
    }
  }
}

)";

// Returns a ProjectContext obtained by parsing the above configuration
// text strings.
std::shared_ptr<ProjectContext> GetTestProject() {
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
  std::shared_ptr<EncodingRegistry> encoding_registry(
      encoding_parse_result.first.release());

  return std::shared_ptr<ProjectContext>(new ProjectContext(
      kCustomerId, kProjectId, metric_registry, encoding_registry));
}

class TestEnvelopeSender : public EnvelopeSenderInterface {
  void Send(const encoder::EnvelopeMaker& envelope_maker) override {}
};

}  // namespace

class TestAppTest : public ::testing::Test {
 public:
  TestAppTest()
      : envelope_sender_(new TestEnvelopeSender()),
        test_app_(GetTestProject(), envelope_sender_, output_stream_) {}

 protected:
  std::shared_ptr<EnvelopeSenderInterface> envelope_sender_;
  std::ostringstream output_stream_;
  TestApp test_app_;
};

TEST_F(TestAppTest, ProcessCommandLineBad) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("this is not a command"));
  EXPECT_EQ("Unrecognized command: this\n", output_stream_.str());
}

TEST_F(TestAppTest, ProcessCommandLineQuit) {
  EXPECT_FALSE(test_app_.ProcessCommandLine("quit"));
}

}  // namespace cobalt

int main(int argc, char** argv) {
  google::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
