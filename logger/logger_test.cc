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
using encoder::ObservationStore;
using encoder::SendRetryerInterface;
using encoder::ShippingManager;
using encoder::SystemDataInterface;
using event_store::EventStore;
using util::EncryptedMessageMaker;

namespace logger {

namespace {

static const size_t kMaxBytesPerObservation = 1024;
static const size_t kMaxBytesPerEnvelope = 2048;
static const size_t kMaxBytesTotal = 4096;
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

class FakeSendRetryer : public SendRetryerInterface {
 public:
  grpc::Status SendToShuffler(
      std::chrono::seconds initial_rpc_deadline,
      std::chrono::seconds overerall_deadline,
      encoder::send_retryer::CancelHandle* cancel_handle,
      const EncryptedMessage& encrypted_message) override {
    messages.push_back(encrypted_message);
    return grpc::Status::OK;
  };

  std::vector<EncryptedMessage> messages;
};

}  // namespace

class LoggerTest : public ::testing::Test {
 protected:
  void SetUp() {
    observation_store_.reset(new MemoryObservationStore(
        kMaxBytesPerObservation, kMaxBytesPerEnvelope, kMaxBytesTotal));
    send_retryer_.reset(new FakeSendRetryer());
    ShippingManager::ScheduleParams scheduling_params(
        ShippingManager::kMaxSeconds, std::chrono::seconds(0));
    util::EncryptedMessageMaker encrypt_to_shuffler("", EncryptedMessage::NONE);
    LegacyShippingManager::SendRetryerParams send_retryer_params(
        std::chrono::seconds(0), std::chrono::seconds(0));
    shipping_manager_.reset(new LegacyShippingManager(
        scheduling_params, observation_store_.get(), &encrypt_to_shuffler,
        send_retryer_params, send_retryer_.get()));

    auto metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(ParseMetricDefinitionsFromString(metric_definitions.get()));
    project_profile_.reset(new ProjectProfile(kCustomerId, kProjectId,
                                              kCustomerName, kProjectName,
                                              std::move(metric_definitions)));
  }

  std::unique_ptr<EventStore> event_store_;
  std::unique_ptr<ObservationStore> observation_store_;
  std::unique_ptr<ShippingManager> shipping_manager_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<ProjectProfile> project_profile_;
  std::unique_ptr<SystemDataInterface> system_data_;
  std::unique_ptr<SendRetryerInterface> send_retryer_;
};

TEST_F(LoggerTest, TestFoo) {
  Logger logger(ClientSecret::GenerateNewSecret(), event_store_.get(),
                observation_store_.get(), shipping_manager_.get(),
                observation_encrypter_.get(), project_profile_.get(),
                system_data_.get());

  EXPECT_EQ(kOK, logger.LogEvent("MyMetric", 42));
}

}  // namespace logger
}  // namespace cobalt
