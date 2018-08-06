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
#include "encoder/encoder.h"
#include "encoder/memory_observation_store.h"
#include "encoder/observation_store.h"
#include "encoder/send_retryer.h"
#include "encoder/shipping_manager.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::LegacyShippingManager;
using encoder::MemoryObservationStore;
using encoder::ObservationStoreUpdateListener;
using encoder::ObservationStoreWriterInterface;
using encoder::SendRetryerInterface;
using encoder::ShippingManager;
using encoder::SystemDataInterface;
using event_store::EventStore;
using util::EncryptedMessageMaker;

namespace logger {

namespace {
static const uint32_t kCustomerId = 1;
static const uint32_t kProjectId = 1;
static const char kCustomerName[] = "Fuchsia";
static const char kProjectName[] = "Cobalt";

static const char kMetricDefinitions[] = R"(
metric {
  metric_name: "MyMetric"
  customer_id: 1
  project_id: 1
  id: 1
  max_event_type_index: 100
}
)";

bool ParseMetricDefinitionsFromString(MetricDefinitions* metric_definitions) {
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

class TestUpdateListener : public ObservationStoreUpdateListener {
 public:
  void NotifyObservationsAdded() override { invocation_count++; }

  int invocation_count = 0;
};
}  // namespace

class LoggerTest : public ::testing::Test {
 protected:
  void SetUp() {
    auto metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(ParseMetricDefinitionsFromString(metric_definitions.get()));
    project_profile_.reset(new ProjectProfile(kCustomerId, kProjectId,
                                              kCustomerName, kProjectName,
                                              std::move(metric_definitions)));
    util::EncryptedMessageMaker encrypt_to_shuffler("", EncryptedMessage::NONE);
  }

  std::unique_ptr<EventStore> event_store_;
  FakeObservationStore observation_store_;
  TestUpdateListener update_listener_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<ProjectProfile> project_profile_;
  std::unique_ptr<SystemDataInterface> system_data_;
};

TEST_F(LoggerTest, TestFoo) {
  Logger logger(ClientSecret::GenerateNewSecret(), event_store_.get(),
                &observation_store_, &update_listener_,
                observation_encrypter_.get(), project_profile_.get(),
                system_data_.get());

  EXPECT_EQ(kOK, logger.LogEvent("MyMetric", 42));
  EXPECT_EQ(1u, observation_store_.messages_received.size());
  EXPECT_EQ(1, update_listener_.invocation_count);
}

}  // namespace logger
}  // namespace cobalt
