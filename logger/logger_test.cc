// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <google/protobuf/text_format.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "./gtest.h"
#include "./observation.pb.h"
#include "./observation2.pb.h"
#include "encoder/encoder.h"
#include "encoder/memory_observation_store.h"
#include "encoder/observation_store.h"
#include "encoder/send_retryer.h"
#include "encoder/shipping_manager.h"
#include "logger/encoder.h"
#include "logger/project_context.h"
#include "logger/status.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::LegacyShippingManager;
using encoder::MemoryObservationStore;
using encoder::ObservationStoreUpdateRecipient;
using encoder::ObservationStoreWriterInterface;
using encoder::SendRetryerInterface;
using encoder::ShippingManager;
using encoder::SystemDataInterface;
using google::protobuf::RepeatedPtrField;
using util::EncryptedMessageMaker;
using util::MessageDecrypter;

namespace logger {

namespace {
static const uint32_t kCustomerId = 1;
static const uint32_t kProjectId = 1;
static const char kCustomerName[] = "Fuchsia";
static const char kProjectName[] = "Cobalt";

static const char kMetricDefinitions[] = R"(
metric {
  metric_name: "ErrorOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 1
  max_event_type_index: 100
  reports: {
    name: "ErrorCountsByType"
    id: 1
    report_type: SIMPLE_OCCURRENCE_COUNT
    local_privacy_noise_level: SMALL
  }
}

metric {
  metric_name: "ReadCacheHits"
  metric_type: EVENT_COUNT
  customer_id: 1
  project_id: 1
  id: 2
  reports: {
    name: "ReachCacheHitCounts"
    id: 1
    report_type: EVENT_COMPONENT_OCCURRENCE_COUNT
  }
}

metric {
  metric_name: "ModuleLoadTime"
  metric_type: ELAPSED_TIME
  customer_id: 1
  project_id: 1
  id: 3
  reports: {
    name: "ModuleLoadTime_Aggregated"
    id: 1
    report_type: NUMERIC_AGGREGATION
  }
  reports: {
    name: "ModuleLoadTime_Histogram"
    id: 2
    report_type: INT_RANGE_HISTOGRAM
  }
  reports: {
    name: "ModuleLoadTime_RawDump"
    id: 3
    report_type: NUMERIC_PERF_RAW_DUMP
  }
}

metric {
  metric_name: "LoginModuleFrameRate"
  metric_type: FRAME_RATE
  customer_id: 1
  project_id: 1
  id: 4
  reports: {
    name: "LoginModuleFrameRate_Aggregated"
    id: 1
    report_type: NUMERIC_AGGREGATION
  }
  reports: {
    name: "LoginModuleFrameRate_Histogram"
    id: 2
    report_type: INT_RANGE_HISTOGRAM
  }
  reports: {
    name: "LoginModuleFrameRate_RawDump"
    id: 3
    report_type: NUMERIC_PERF_RAW_DUMP
  }
}

metric {
  metric_name: "LedgerMemoryUsage"
  metric_type: MEMORY_USAGE
  customer_id: 1
  project_id: 1
  id: 5
  reports: {
    name: "LedgerMemoryUsage_Aggregated"
    id: 1
    report_type: NUMERIC_AGGREGATION
  }
  reports: {
    name: "LedgerMemoryUsage_Histogram"
    id: 2
    report_type: INT_RANGE_HISTOGRAM
  }
}

metric {
  metric_name: "FileSystemWriteTimes"
  metric_type: INT_HISTOGRAM
  int_buckets: {
    linear: {
      floor: 0
      num_buckets: 10
      step_size: 1
    }
  }
  customer_id: 1
  project_id: 1
  id: 6
  reports: {
    name: "FileSystemWriteTimes_Histogram"
    id: 1
    report_type: INT_RANGE_HISTOGRAM
  }
}

metric {
  metric_name: "ModuleDownloads"
  metric_type: STRING_USED
  customer_id: 1
  project_id: 1
  id: 7
  reports: {
    name: "ModuleDownloads_HeavyHitters"
    id: 1
    report_type: HIGH_FREQUENCY_STRING_COUNTS
    local_privacy_noise_level: SMALL
    expected_population_size: 20000
    expected_string_set_size: 10000
  }
  reports: {
    name: "ModuleDownloads_WithThreshold"
    id: 2
    report_type: STRING_COUNTS_WITH_THRESHOLD
    threshold: 200
  }
}
)";

bool PopulateMetricDefinitions(MetricDefinitions* metric_definitions) {
  google::protobuf::TextFormat::Parser parser;
  return parser.ParseFromString(kMetricDefinitions, metric_definitions);
}

Logger::HistogramPtr NewHistogram(std::vector<uint32_t> indices,
                                  std::vector<uint32_t> counts) {
  CHECK(indices.size() == counts.size());
  Logger::HistogramPtr histogram =
      std::make_unique<RepeatedPtrField<HistogramBucket>>();
  for (auto i = 0u; i < indices.size(); i++) {
    auto* bucket = histogram->Add();
    bucket->set_index(indices[i]);
    bucket->set_count(counts[i]);
  }
  return histogram;
}

class FakeObservationStore : public ObservationStoreWriterInterface {
 public:
  StoreStatus AddEncryptedObservation(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) override {
    messages_received.emplace_back(std::move(message));
    metadata_received.emplace_back(std::move(metadata));
    return kOk;
  }

  std::vector<std::unique_ptr<EncryptedMessage>> messages_received;
  std::vector<std::unique_ptr<ObservationMetadata>> metadata_received;
};

class TestUpdateRecipient : public ObservationStoreUpdateRecipient {
 public:
  void NotifyObservationsAdded() override { invocation_count++; }

  int invocation_count = 0;
};
}  // namespace

class LoggerTest : public ::testing::Test {
 protected:
  void SetUp() {
    auto metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(PopulateMetricDefinitions(metric_definitions.get()));
    project_context_.reset(new ProjectContext(kCustomerId, kProjectId,
                                              kCustomerName, kProjectName,
                                              std::move(metric_definitions)));
    observation_encrypter_.reset(
        new EncryptedMessageMaker("", EncryptedMessage::NONE));

    encoder_.reset(
        new Encoder(ClientSecret::GenerateNewSecret(), system_data_.get()));
    logger_.reset(new Logger(encoder_.get(), &observation_store_,
                             &update_recipient_, observation_encrypter_.get(),
                             project_context_.get()));
  }

  // |observations| should be a vector whose size is equal to the number
  // of expected observations.
  bool FetchImmediateObservtions(std::vector<Observation2>* observations) {
    CHECK(observations);
    size_t expected_num_received = observations->size();
    auto num_received = observation_store_.messages_received.size();
    EXPECT_EQ(num_received, expected_num_received);
    if (num_received != expected_num_received) {
      return false;
    }
    num_received = update_recipient_.invocation_count;
    EXPECT_EQ(num_received, expected_num_received);
    if (num_received != expected_num_received) {
      return false;
    }
    MessageDecrypter message_decrypter("");
    for (auto i = 0u; i < expected_num_received; i++) {
      bool isNull = (observation_store_.messages_received[i].get() == nullptr);
      EXPECT_FALSE(isNull);
      if (isNull) {
        return false;
      }
      bool successfullyDeserialized = message_decrypter.DecryptMessage(
          *(observation_store_.messages_received[0]), &(observations->at(i)));
      EXPECT_TRUE(successfullyDeserialized);
      if (!successfullyDeserialized) {
        return false;
      }
      bool has_random_id = !(observations->at(i).random_id().empty());
      EXPECT_TRUE(has_random_id);
      if (!successfullyDeserialized) {
        return false;
      }
    }

    return true;
  }

  bool FetchSingleImmediateObservtion(Observation2* observation) {
    std::vector<Observation2> observations(1);
    if (!FetchImmediateObservtions(&observations)) {
      return false;
    }
    *observation = observations[0];
    return true;
  }

  bool CheckNumericEventObservations(size_t expected_num_observations,
                                     uint32_t expected_event_type_index,
                                     const std::string expected_component_name,
                                     int64_t expected_int_value) {
    std::vector<Observation2> observations(expected_num_observations);
    if (!FetchImmediateObservtions(&observations)) {
      return false;
    }
    for (auto i = 0u; i < expected_num_observations; i++) {
      const auto& numeric_event = observations[i].numeric_event();
      EXPECT_EQ(expected_event_type_index, numeric_event.event_type_index());
      if (expected_event_type_index != numeric_event.event_type_index()) {
        return false;
      }
      // TODO(rudominer) Should be checking the hash of the component name.
      EXPECT_EQ(expected_component_name, numeric_event.component_name_hash());
      if (expected_component_name != numeric_event.component_name_hash()) {
        return false;
      }
      EXPECT_EQ(expected_int_value, numeric_event.value());
      if (expected_int_value != numeric_event.value()) {
        return false;
      }
    }
    return true;
  }

  std::unique_ptr<Encoder> encoder_;
  std::unique_ptr<Logger> logger_;
  FakeObservationStore observation_store_;
  TestUpdateRecipient update_recipient_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<ProjectContext> project_context_;
  std::unique_ptr<SystemDataInterface> system_data_;
};

TEST_F(LoggerTest, LogEvent) {
  ASSERT_EQ(kOK, logger_->LogEvent("ErrorOccurred", 42));
  Observation2 observation;
  ASSERT_TRUE(FetchSingleImmediateObservtion(&observation));
  ASSERT_TRUE(observation.has_basic_rappor());
  EXPECT_FALSE(observation.basic_rappor().data().empty());
}

TEST_F(LoggerTest, LogEventcount) {
  ASSERT_EQ(kOK,
            logger_->LogEventCount("ReadCacheHits", 43, "component2", 1, 303));
  EXPECT_TRUE(CheckNumericEventObservations(1, 43u, "component2", 303));
}

TEST_F(LoggerTest, LogElapsedTime) {
  ASSERT_EQ(kOK,
            logger_->LogElapsedTime("ModuleLoadTime", 44, "component4", 4004));
  EXPECT_TRUE(CheckNumericEventObservations(3, 44u, "component4", 4004));
}

TEST_F(LoggerTest, LogFrameRate) {
  ASSERT_EQ(kOK, logger_->LogFrameRate("LoginModuleFrameRate", 45, "component5",
                                       5.123));
  EXPECT_TRUE(CheckNumericEventObservations(3, 45u, "component5", 5123));
}

TEST_F(LoggerTest, LogMemoryUsage) {
  ASSERT_EQ(
      kOK, logger_->LogMemoryUsage("LedgerMemoryUsage", 46, "component6", 606));
  EXPECT_TRUE(CheckNumericEventObservations(2, 46u, "component6", 606));
}

TEST_F(LoggerTest, LogIntHistogram) {
  std::vector<uint32_t> indices = {0, 1, 2, 3};
  std::vector<uint32_t> counts = {100, 101, 102, 103};
  auto histogram = NewHistogram(indices, counts);
  ASSERT_EQ(kOK, logger_->LogIntHistogram("FileSystemWriteTimes", 47,
                                          "component7", std::move(histogram)));
  Observation2 observation;
  ASSERT_TRUE(FetchSingleImmediateObservtion(&observation));
  ASSERT_TRUE(observation.has_histogram());
  auto histogram_observation = observation.histogram();
  EXPECT_EQ(47u, histogram_observation.event_type_index());
  EXPECT_EQ("component7", histogram_observation.component_name_hash());
  EXPECT_EQ(static_cast<size_t>(histogram_observation.buckets_size()),
            indices.size());
  for (auto i = 0u; i < indices.size(); i++) {
    const auto& bucket = histogram_observation.buckets(i);
    EXPECT_EQ(bucket.index(), indices[i]);
    EXPECT_EQ(bucket.count(), counts[i]);
  }
}

TEST_F(LoggerTest, LogString) {
  ASSERT_EQ(kOK, logger_->LogString("ModuleDownloads", "www.mymodule.com"));
  std::vector<Observation2> observations(2);
  ASSERT_TRUE(FetchImmediateObservtions(&observations));
  {
    ASSERT_TRUE(observations[0].has_string_rappor());
    EXPECT_FALSE(observations[0].string_rappor().data().empty());
  }
  {
    ASSERT_TRUE(observations[1].has_forculus())
        << observations[1].observation_type_case();
    EXPECT_FALSE(observations[1].forculus().ciphertext().empty());
  }
}

}  // namespace logger
}  // namespace cobalt
