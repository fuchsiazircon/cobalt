// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "./gtest.h"
#include "./logging.h"
#include "encoder/client_secret.h"
#include "encoder/encoder.h"
#include "encoder/file_observation_store.h"
#include "encoder/posix_fs.h"
// Generated from file_observation_store_test_config.yaml
#include "encoder/file_observation_store_test_config.h"

namespace cobalt {
namespace encoder {

using config::ClientConfig;

namespace {

// These values must match the values specified in the invocation of
// generate_test_config_h() in CMakeLists.txt. and in the invocation of
// cobalt_config_header("generate_shipping_manager_test_config") in BUILD.gn.
const uint32_t kCustomerId = 1;
const uint32_t kProjectId = 1;

const size_t kNoOpEncodingByteOverhead = 47;
const size_t kMaxBytesPerObservation = 100;
const size_t kMaxBytesPerEnvelope = 400;
const size_t kMaxBytesTotal = 1000;
// Note(rudominer) Because kMinEnvelopeSendSize = 170 and
// kMaxBytesPerEnvelope = 200, and our tests use Observations of size
// 40 bytes, the worker thread will attempt to send Envelopes that contain
// exactly 5, 40-byte Observations. (4 * 40 < 170 and 6 * 40 > 200 ).
const size_t kMinEnvelopeSendSize = 170;

const std::string &test_dir_base = "/tmp/fos_test";

std::string GetTestDirName(const std::string &base) {
  std::stringstream fname;
  fname << base << "_"
        << std::chrono::system_clock::now().time_since_epoch().count();
  return fname.str();
}

// Returns a ProjectContext obtained by parsing the configuration specified
// in shipping_manager_test_config.yaml
std::shared_ptr<ProjectContext> GetTestProject() {
  // Parse the base64-encoded, serialized CobaltConfig in
  // shipping_manager_test_config.h. This is generated from
  // shipping_manager_test_config.yaml. Edit that yaml file to make changes. The
  // variable name below, |cobalt_config_base64|, must match what is
  // specified in the build files.
  std::unique_ptr<ClientConfig> client_config =
      ClientConfig::CreateFromCobaltConfigBase64(cobalt_config_base64);
  EXPECT_NE(nullptr, client_config);

  return std::shared_ptr<ProjectContext>(new ProjectContext(
      kCustomerId, kProjectId,
      std::shared_ptr<ClientConfig>(client_config.release())));
}

class FakeSystemData : public SystemDataInterface {
 public:
  FakeSystemData() {
    system_profile_.set_os(SystemProfile::FUCHSIA);
    system_profile_.set_arch(SystemProfile::ARM_64);
    system_profile_.set_board_name("Fake Board Name");
  }

  const SystemProfile &system_profile() const override {
    return system_profile_;
  };

  static void CheckSystemProfile(const Envelope &envelope) {
    // SystemProfile is not placed in the envelope at this time.
    EXPECT_EQ(SystemProfile::UNKNOWN_OS, envelope.system_profile().os());
    EXPECT_EQ(SystemProfile::UNKNOWN_ARCH, envelope.system_profile().arch());
    EXPECT_EQ("", envelope.system_profile().board_name());
  }

 private:
  SystemProfile system_profile_;
};

class FileObservationStoreTest : public ::testing::Test {
 public:
  FileObservationStoreTest()
      : encryption_manager_("", EncryptedMessage::NONE, "",
                            EncryptedMessage::NONE),
        test_dir_name_(GetTestDirName(test_dir_base)),
        store_(kMaxBytesPerObservation, kMaxBytesPerEnvelope, kMaxBytesTotal,
               kMinEnvelopeSendSize, std::make_unique<PosixFS>(),
               test_dir_name_),
        project_(GetTestProject()),
        encoder_(project_, ClientSecret::GenerateNewSecret(), &system_data_) {}

  void TearDown() override { store_.Delete(); }

  ObservationStore::StoreStatus AddObservation(
      size_t num_bytes, uint32_t metric_id = kDefaultMetricId) {
    CHECK(num_bytes > kNoOpEncodingByteOverhead) << " num_bytes=" << num_bytes;
    Encoder::Result result = encoder_.EncodeString(
        metric_id, kNoOpEncodingId,
        std::string("x", num_bytes - kNoOpEncodingByteOverhead));
    auto message = std::make_unique<EncryptedMessage>();
    encryption_manager_.EncryptToAnalyzer(*result.observation, message.get());
    return store_.AddMessageAndMetadata(std::move(message),
                                        std::move(result.metadata));
  }

 private:
  EncryptionManager encryption_manager_;
  std::string test_dir_name_;

 protected:
  FileObservationStore store_;
  FakeSystemData system_data_;
  std::shared_ptr<ProjectContext> project_;
  Encoder encoder_;
};

}  // namespace

TEST_F(FileObservationStoreTest, AddRetrieveSingleObservation) {
  EXPECT_EQ(ObservationStore::kOk, AddObservation(50));
  auto envelope = store_.GetEnvelopeContainer();
  // Since we haven't written kMaxBytesPerEnvelope yet, there are no finalized
  // envelopes to read.
  EXPECT_EQ(envelope, nullptr);
}

TEST_F(FileObservationStoreTest, AddRetrieveFullEnvelope) {
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100));
  }

  auto envelope = store_.GetEnvelopeContainer();
  // Since we haven't written kMaxBytesPerEnvelope yet, there are no finalized
  // envelopes to read.
  ASSERT_NE(envelope, nullptr);
  auto read_env = envelope->ReadEnvelope();
  EXPECT_EQ(read_env.batch_size(), 1);
  EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), 4);
}

TEST_F(FileObservationStoreTest, AddRetrieveMultipleFullEnvelopes) {
  for (int i = 0; i < 5 * 4; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100));
  }

  for (int i = 0; i < 5; i++) {
    auto envelope = store_.GetEnvelopeContainer();
    ASSERT_NE(envelope, nullptr);
    auto read_env = envelope->ReadEnvelope();
    EXPECT_EQ(read_env.batch_size(), 1);
    EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), 4);
  }
}

TEST_F(FileObservationStoreTest, Add2FullAndReturn1) {
  for (int i = 0; i < 2 * 4; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100));
  }

  auto first_envelope = store_.GetEnvelopeContainer();
  ASSERT_NE(first_envelope, nullptr);
  auto second_envelope = store_.GetEnvelopeContainer();
  ASSERT_NE(second_envelope, nullptr);
  EXPECT_EQ(store_.Size(), 0u);
  auto first_size = first_envelope->Size();

  // Delete the second envelope
  second_envelope = nullptr;
  EXPECT_EQ(store_.Size(), 0u);

  std::deque<std::unique_ptr<ObservationStore::EnvelopeContainer>> container;
  container.push_back(std::move(first_envelope));
  store_.ReturnEnvelopes(std::move(container));
  EXPECT_EQ(store_.Size(), first_size);
}

TEST_F(FileObservationStoreTest, TestEmpty) {
  // FileObservationStore reports that it is empty until the in progress file is
  // finalized.
  for (int i = 0; i < 4; i++) {
    EXPECT_TRUE(store_.Empty());
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100));
  }
  EXPECT_FALSE(store_.Empty());
}

TEST_F(FileObservationStoreTest, TestSize) {
  // FileObservationStore reports size only when the in progress file is
  // finalized.
  size_t expected_size = 0;
  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 4; j++) {
      EXPECT_EQ(store_.Size(), expected_size);
      EXPECT_EQ(ObservationStore::kOk, AddObservation(100));
    }
    expected_size += kMaxBytesPerEnvelope;
  }
  for (int i = 0; i < 5; i++) {
    auto envelope = store_.GetEnvelopeContainer();
    expected_size -= kMaxBytesPerEnvelope;
    ASSERT_NE(envelope, nullptr);
    EXPECT_EQ(store_.Size(), expected_size);
    EXPECT_EQ(envelope->Size(), kMaxBytesPerEnvelope);
    auto read_env = envelope->ReadEnvelope();
    EXPECT_EQ(read_env.batch_size(), 1);
    EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), 4);
  }
}

}  // namespace encoder
}  // namespace cobalt
