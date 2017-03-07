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
using encoder::EnvelopeMaker;
using encoder::ProjectContext;

namespace {
const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;
const char kAnalyzerPublicKey[] = "Not Curently Used";
const char kShufflerPublicKey[] = "Not Curently Used";

const char* const kMetricConfigText = R"(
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

const char* const kEncodingConfigText = R"(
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

// Returns a ProjectContext obtained by parsing the above configuration text
// strings.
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

// An implementation of EnvelopeSenderInterface that just stores the
// arguments for inspection by a test.
class FakeEnvelopeSender : public EnvelopeSenderInterface {
 public:
  void Send(const EnvelopeMaker& envelope_maker, bool skip_shuffler) override {
    // Copy the EnvelopeMaker's Envelope.
    envelope = Envelope(envelope_maker.envelope());
    this->skip_shuffler = skip_shuffler;
  }

  bool skip_shuffler;
  Envelope envelope;
};

Observation ParseUnencryptedObservation(const EncryptedMessage& em) {
  Observation observation;
  EXPECT_EQ(EncryptedMessage::NONE, em.scheme());
  observation.ParseFromString(em.ciphertext());
  return observation;
}

}  // namespace

class TestAppTest : public ::testing::Test {
 public:
  TestAppTest()
      : fake_sender_(new FakeEnvelopeSender()),
        test_app_(GetTestProject(), fake_sender_,
                  std::string(kAnalyzerPublicKey),
                  std::string(kShufflerPublicKey),
                  EncryptedMessage::NONE,
                  &output_stream_) {}

 protected:
  // Clears the contents of the TestApp's output stream and returns the
  // contents prior to clearing.
  std::string ClearOutput() {
    std::string s = output_stream_.str();
    output_stream_.str("");
    return s;
  }

  // Does the current contents of the TestApp's output stream contain the
  // given text.
  bool OutputContains(const std::string text) {
    return -1 != output_stream_.str().find(text);
  }

  // Is the TestApp's output stream curently empty?
  bool NoOutput() { return output_stream_.str().empty(); }

  // The FakeEnvelpeSender that the TestApp has been given.
  std::shared_ptr<FakeEnvelopeSender> fake_sender_;

  // The output stream that the TestApp has been given.
  std::ostringstream output_stream_;

  // The TestApp under test.
  TestApp test_app_;
};

// Tests processing a bad command line.
TEST_F(TestAppTest, ProcessCommandLineBad) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("this is not a command"));
  EXPECT_TRUE(OutputContains("Unrecognized command: this"));
}

// Tests processing the "help" command
TEST_F(TestAppTest, ProcessCommandLineHelp) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("help"));
  // We don't want to test the actual output too rigorously because that would
  // be a very fragile test. Just doing a sanity test.
  EXPECT_TRUE(OutputContains("Print this help message."));
  EXPECT_TRUE(
      OutputContains("Encode <num> independent copies of the string "
                     "or integer value <val>."));
}

// Tests processing a bad encode command line.
TEST_F(TestAppTest, ProcessCommandLineEncodeBad) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode"));
  EXPECT_TRUE(OutputContains("Malformed encode command."));

  ClearOutput();
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode foo"));
  EXPECT_TRUE(OutputContains("Malformed encode command."));

  ClearOutput();
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode foo bar"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of foo."));

  ClearOutput();
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode -1 bar"));
  EXPECT_TRUE(OutputContains("<num> must be a positive integer: -1"));

  ClearOutput();
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode 3.14 bar"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of 3.14."));
}

// Tests processing a bad send command line.
TEST_F(TestAppTest, ProcessCommandLineSendBad) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("send foo"));
  EXPECT_TRUE(OutputContains("The send command doesn't take any arguments."));
}

// Tests processing an encode and send operation.
TEST_F(TestAppTest, ProcessCommandLineEncodeAndSend) {
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode 19 www.AAAA"));
  EXPECT_TRUE(test_app_.ProcessCommandLine("encode 20 www.BBBB"));
  EXPECT_TRUE(test_app_.ProcessCommandLine("send"));
  EXPECT_TRUE(NoOutput());
  EXPECT_FALSE(fake_sender_->skip_shuffler);
  // The received envelope should contain 1 batch.
  const Envelope& envelope = fake_sender_->envelope;
  EXPECT_EQ(1, envelope.batch_size());
  // That batch should contain 39 messages.
  const ObservationBatch& batch = envelope.batch(0);
  EXPECT_EQ(39, batch.encrypted_observation_size());
  // The metric ID should be the default value of 1.
  EXPECT_EQ(1, batch.meta_data().metric_id());
  // All of the Observations should have a single part named "url" that has an
  // encoding config ID of the default value of 1.
  for (const auto& encrypted_message : batch.encrypted_observation()) {
    auto observation = ParseUnencryptedObservation(encrypted_message);
    EXPECT_EQ(1, observation.parts_size());
    auto part = observation.parts().at("url");
    EXPECT_EQ(1, part.encoding_config_id());
  }
}

// Tests processing the "quit" command
TEST_F(TestAppTest, ProcessCommandLineQuit) {
  EXPECT_FALSE(test_app_.ProcessCommandLine("quit"));
  EXPECT_TRUE(NoOutput());
}

}  // namespace cobalt

int main(int argc, char** argv) {
  google::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
