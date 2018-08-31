// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#import "tools/test_app2/test_app.h"

#include <google/protobuf/text_format.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gflags/gflags.h"
#include "glog/logging.h"
#include "logger/project_context.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

using logger::ProjectContext;

DECLARE_uint32(num_clients);
DECLARE_string(values);

namespace {
static const uint32_t kCustomerId = 1;
static const uint32_t kProjectId = 1;
static const char kCustomerName[] = "Fuchsia";
static const char kProjectName[] = "Cobalt";
static const char kErrorOccurredMetricName[] = "ErrorOccurred";
static const char kCacheMissMetricName[] = "CacheMiss";

const char* const kMetricDefinitions = R"(
etric {
  metric_name: "ErrorOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 1
  max_event_type_index: 100
  reports: {
    report_name: "ErrorCountsByType"
    id: 123
    report_type: SIMPLE_OCCURRENCE_COUNT
    local_privacy_noise_level: SMALL
  }
}

metric {
  metric_name: "CacheMiss"
  metric_type: EVENT_COUNT
  customer_id: 1
  project_id: 1
  id: 2
  reports: {
    report_name: "CacheMissCounts"
    id: 111
    report_type: EVENT_COMPONENT_OCCURRENCE_COUNT
  }
}

)";

bool PopulateMetricDefinitions(MetricDefinitions* metric_definitions) {
  google::protobuf::TextFormat::Parser parser;
  return parser.ParseFromString(kMetricDefinitions, metric_definitions);
}

// Parses the |ciphertext| field of the given EncryptedMessage assuming
// it contains the unencrypted serialized bytes of an Observation.
Observation ParseUnencryptedObservation(const EncryptedMessage& em) {
  Observation observation;
  EXPECT_EQ(EncryptedMessage::NONE, em.scheme());
  observation.ParseFromString(em.ciphertext());
  return observation;
}

class TestLoggerFactory : public LoggerFactory {
 public:
  std::unique_ptr<logger::LoggerInterface> NewLogger() override;

  const logger::ProjectContext* project_context() override;
  bool SendAccumulatedObservtions() override;
};

std::unique_ptr<logger::LoggerInterface> TestLoggerFactory::NewLogger() {
  return nullptr;
}

const logger::ProjectContext* TestLoggerFactory::project_context() {
  return nullptr;
}

bool TestLoggerFactory::SendAccumulatedObservtions() { return true; }

}  // namespace

// Tests of the TestApp class.
class TestAppTest : public ::testing::Test {
 public:
  void SetUp() {
    auto metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(PopulateMetricDefinitions(metric_definitions.get()));
    project_context_.reset(new ProjectContext(kCustomerId, kProjectId,
                                              kCustomerName, kProjectName,
                                              std::move(metric_definitions)));
    std::unique_ptr<LoggerFactory> logger_factory(new TestLoggerFactory());
    test_app_.reset(new TestApp(std::move(logger_factory),
                                kErrorOccurredMetricName, TestApp::kInteractive,
                                &output_stream_));
  }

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
    return std::string::npos != output_stream_.str().find(text);
  }

  // Is the TestApp's output stream curently empty?
  bool NoOutput() { return output_stream_.str().empty(); }

  std::unique_ptr<ProjectContext> project_context_;

  // The output stream that the TestApp has been given.
  std::ostringstream output_stream_;

  // The TestApp under test.
  std::unique_ptr<TestApp> test_app_;
};

//////////////////////////////////////
// Tests of interactive mode.
/////////////////////////////////////

// Tests processing a bad command line.
TEST_F(TestAppTest, ProcessCommandLineBad) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("this is not a command"));
  EXPECT_TRUE(OutputContains("Unrecognized command: this"));
}

// Tests processing the "help" command
TEST_F(TestAppTest, ProcessCommandLineHelp) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("help"));
  // We don't want to test the actual output too rigorously because that would
  // be a very fragile test. Just doing a sanity test.
  EXPECT_TRUE(OutputContains("Print this help message."));
  EXPECT_TRUE(
      OutputContains("Encode <num> independent copies of the string "
                     "or integer value <val>, or index <n> if"));
}

// Tests processing a bad set command line.
TEST_F(TestAppTest, ProcessCommandLineSetBad) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("set"));
  EXPECT_TRUE(OutputContains("Malformed set command."));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set a b c"));
  EXPECT_TRUE(OutputContains("Malformed set command."));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set a b"));
  EXPECT_TRUE(OutputContains("a is not a settable parameter"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric b"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of b."));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding b"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of b."));
  ClearOutput();
}

// Tests processing the set and ls commands
TEST_F(TestAppTest, ProcessCommandLineSetAndLs) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("ls"));
  EXPECT_TRUE(OutputContains("Metric ID: 1"));
  EXPECT_TRUE(OutputContains("Encoding Config ID: 1"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric 2"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("ls"));
  EXPECT_TRUE(OutputContains("Metric ID: 2"));
  EXPECT_TRUE(OutputContains("Encoding Config ID: 1"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding 2"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("ls"));
  EXPECT_TRUE(OutputContains("Metric ID: 2"));
  EXPECT_TRUE(OutputContains("Encoding Config ID: 2"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("ls"));
  EXPECT_TRUE(OutputContains("Metric ID: 2"));
  EXPECT_TRUE(OutputContains("Encoding Config ID: 2"));
  ClearOutput();
}

// Tests processing a bad show command line.
TEST_F(TestAppTest, ProcessCommandLineShowBad) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("show"));
  EXPECT_TRUE(OutputContains("Expected 'show config'."));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("show confi"));
  EXPECT_TRUE(OutputContains("Expected 'show config'."));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config foo"));
  EXPECT_TRUE(OutputContains("Expected 'show config'."));
  ClearOutput();
}

// Tests processing the set and show config commands
TEST_F(TestAppTest, ProcessCommandLineSetAndShowConfig) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("Fuchsia Popular URLs"));
  EXPECT_TRUE(OutputContains("One string part named \"url\": A URL."));
  EXPECT_TRUE(OutputContains("Forculus threshold=20"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric 2"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("Fuchsia Usage by Hour"));
  EXPECT_TRUE(
      OutputContains("One int part named \"hour\": An integer from 0 to 23 "
                     "representing the hour of the day."));
  EXPECT_TRUE(OutputContains("Forculus threshold=20"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding 2"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("Fuchsia Usage by Hour"));
  EXPECT_TRUE(
      OutputContains("One int part named \"hour\": An integer from 0 to 23 "
                     "representing the hour of the day."));
  EXPECT_TRUE(OutputContains("Basic Rappor"));
  EXPECT_TRUE(OutputContains("p=0.1, q=0.9"));
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric 3"));
  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding 3"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("Fuchsia Fruit Consumption and Rating"));
  EXPECT_TRUE(
      OutputContains("One int part named \"rating\": An integer from 0 to 10"));
  EXPECT_TRUE(
      OutputContains("One string part named \"fruit\": The name of a fruit "
                     "that was consumed."));
  EXPECT_TRUE(OutputContains("Basic Rappor"));
  EXPECT_TRUE(OutputContains("p=0.01, q=0.99")) << output_stream_.str();
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric 4"));
  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding 5"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("Fuchsia Rare Events")) << output_stream_.str();
  EXPECT_TRUE(OutputContains(
      "One indexed part named \"event\": The index of the event type"));
  EXPECT_TRUE(OutputContains("Basic Rappor"));
  EXPECT_TRUE(OutputContains("p=0.2, q=0.8"));
  EXPECT_TRUE(OutputContains("Categories:"));
  EXPECT_TRUE(OutputContains("num_categories: 100")) << output_stream_.str();
  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("set metric 5"));
  EXPECT_TRUE(test_app_->ProcessCommandLine("set encoding 6"));
  EXPECT_TRUE(NoOutput());

  EXPECT_TRUE(test_app_->ProcessCommandLine("show config"));
  EXPECT_TRUE(OutputContains("There is no metric with id=5."));
  EXPECT_TRUE(OutputContains("There is no encoding config with id=6."));
  ClearOutput();
}

// Tests processing a bad encode command line.
TEST_F(TestAppTest, ProcessCommandLineEncodeBad) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("encode"));
  EXPECT_TRUE(OutputContains("Malformed encode command."));
  ClearOutput();
  EXPECT_TRUE(test_app_->ProcessCommandLine("encode foo"));
  EXPECT_TRUE(OutputContains("Malformed encode command."));

  ClearOutput();
  EXPECT_TRUE(test_app_->ProcessCommandLine("encode foo bar"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of foo."));

  ClearOutput();

  EXPECT_TRUE(test_app_->ProcessCommandLine("encode -1 bar"));
  EXPECT_TRUE(OutputContains("<num> must be a positive integer: -1"));

  ClearOutput();
  EXPECT_TRUE(test_app_->ProcessCommandLine("encode 3.14 bar"));
  EXPECT_TRUE(OutputContains("Expected positive integer instead of 3.14."));
}

// Tests processing a bad send command line.
TEST_F(TestAppTest, ProcessCommandLineSendBad) {
  EXPECT_TRUE(test_app_->ProcessCommandLine("send foo"));
  EXPECT_TRUE(OutputContains("The send command doesn't take any arguments."));
}
}  // namespace cobalt

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  google::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);
  return RUN_ALL_TESTS();
}
