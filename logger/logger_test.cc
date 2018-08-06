// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <google/protobuf/text_format.h>

#include <memory>
#include <string>
#include <utility>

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
using event_store::EventStore;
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
  metric_name: "FooOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 1
  max_event_type_index: 100
  reports: {
    name: "FooTypeOccurrenceCounts"
    id: 1
    report_type: SIMPLE_OCCURRENCE_COUNT
    local_privacy_noise_level: SMALL
  }
}

metric {
  metric_name: "BarCounts"
  metric_type: EVENT_COUNT
  customer_id: 1
  project_id: 1
  id: 2
  reports: {
    name: "BarTypeOccurrenceCounts"
    id: 1
    report_type: EVENT_COMPONENT_OCCURRENCE_COUNT
  }
}
)";

bool PopulateMetricDefinitions(MetricDefinitions* metric_definitions) {
  google::protobuf::TextFormat::Parser parser;
  return parser.ParseFromString(kMetricDefinitions, metric_definitions);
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

  bool FetchSingleImmediateObservtion(Observation2* observation) {
    auto num_received = observation_store_.messages_received.size();
    EXPECT_EQ(num_received, 1u);
    if (num_received != 1u) {
      return false;
    }
    num_received = update_recipient_.invocation_count;
    EXPECT_EQ(num_received, 1u);
    if (num_received != 1u) {
      return false;
    }
    bool isNull = (observation_store_.messages_received[0].get() == nullptr);
    EXPECT_FALSE(isNull);
    if (isNull) {
      return false;
    }
    MessageDecrypter message_decrypter("");
    bool successfullyDeserialized = message_decrypter.DecryptMessage(
        *(observation_store_.messages_received[0]), observation);
    EXPECT_TRUE(successfullyDeserialized);
    if (!successfullyDeserialized) {
      return false;
    }
    bool hasRandomId = !(observation->random_id().empty());
    EXPECT_TRUE(hasRandomId);
    return hasRandomId;
  }

  std::unique_ptr<Encoder> encoder_;
  std::unique_ptr<Logger> logger_;
  FakeObservationStore observation_store_;
  TestUpdateRecipient update_recipient_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<ProjectContext> project_context_;
  std::unique_ptr<SystemDataInterface> system_data_;
};

TEST_F(LoggerTest, TestLogEvent) {
  ASSERT_EQ(kOK, logger_->LogEvent("FooOccurred", 42));
  Observation2 observation;
  ASSERT_TRUE(FetchSingleImmediateObservtion(&observation));
  ASSERT_TRUE(observation.has_basic_rappor());
  EXPECT_FALSE(observation.basic_rappor().data().empty());
}

TEST_F(LoggerTest, TestLogEventcount) {
  ASSERT_EQ(kOK,
            logger_->LogEventCount("BarCounts", 42, "component1", 101, 202));
  Observation2 observation;
  ASSERT_TRUE(FetchSingleImmediateObservtion(&observation));
  ASSERT_TRUE(observation.has_numeric_event());
  const auto& numeric_event = observation.numeric_event();
  EXPECT_EQ(42u, numeric_event.event_type_index());
  // TODO(rudominer) Should be checking the hash of the component name.
  EXPECT_EQ("component1", numeric_event.component_name_hash());
  EXPECT_EQ(202, numeric_event.value());
}

}  // namespace logger
}  // namespace cobalt
