// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/observation_store/hybrid_observation_store.h"

#include <memory>
#include <streambuf>

#include "gtest/gtest.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/lib/util/file_system.h"
#include "src/lib/util/mock_file_system.h"
#include "src/lib/util/posix_file_system.h"
#include "src/observation_store/observation_store.h"
#include "third_party/statusor/statusor.h"

namespace cobalt::observation_store {

using ::testing::_;
using ::testing::AtLeast;
using ::testing::ByMove;
using ::testing::MatchesRegex;
using ::testing::Return;

namespace {

const uint32_t kCustomerId = 11;
const uint32_t kProjectId = 12;
const uint32_t kMetricId = 13;

const size_t kMaxBytesPerObservation = 100;
const size_t kMaxBytesPerEnvelope = 400;
const size_t kMaxBytesTotal = 10000;

constexpr char test_dir_base[] = "/tmp/fos_test";

std::string GetTestDirName(const std::string& base) {
  std::stringstream fname;
  fname << base << "_"
        << std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
               .count();
  return fname.str();
}

class HybridObservationStoreTest : public ::testing::Test {
 public:
  HybridObservationStoreTest()
      : test_dir_name_(GetTestDirName(test_dir_base)),
        encrypt_(util::EncryptedMessageMaker::MakeUnencrypted()) {
    MakeStore(std::make_unique<util::PosixFileSystem>());
  }

  void MakeStore(std::unique_ptr<util::FileSystem> fs) {
    store_ =
        std::make_unique<HybridObservationStore>(kMaxBytesPerObservation, kMaxBytesPerEnvelope,
                                                 kMaxBytesTotal, std::move(fs), test_dir_name_);
  }

  void TearDown() override { store_->Delete(); }

  // Adds an Observation to the FileObservationStore with the given |metric_id|
  // and such that FileObservationStore will consider the size of the
  // Observation to be equal to  |num_bytes|.
  ObservationStore::StoreStatus AddObservation(size_t num_bytes, uint32_t metric_id = kMetricId) {
    auto message = std::make_unique<EncryptedMessage>();
    // We subtract 1 from |num_bytes| because FileObservationStore adds one
    // to its definition of size.
    CHECK(num_bytes > 1);
    message->set_ciphertext(std::string(num_bytes - 1, 'x'));
    auto metadata = std::make_unique<ObservationMetadata>();
    metadata->set_customer_id(kCustomerId);
    metadata->set_project_id(kProjectId);
    metadata->set_metric_id(metric_id);
    return store_->StoreObservation(std::move(message), std::move(metadata));
  }

  std::unique_ptr<ObservationStore::EnvelopeHolder> TakeNextEnvelopeHolder() {
    return store_->TakeNextEnvelopeHolder();
  }

  util::EncryptedMessageMaker* encrypter() { return encrypt_.get(); }

 protected:
  std::string test_dir_name_;
  std::unique_ptr<HybridObservationStore> store_;
  std::unique_ptr<util::EncryptedMessageMaker> encrypt_;
};

}  // namespace

TEST_F(HybridObservationStoreTest, AddRetrieveSingleObservation) {
  EXPECT_EQ(ObservationStore::StoreStatus::kOk, AddObservation(50));
  auto envelope = TakeNextEnvelopeHolder();
  EXPECT_NE(envelope, nullptr);
}

TEST_F(HybridObservationStoreTest, AddRetrieveFullEnvelope) {
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(kMaxBytesPerObservation));
  }

  auto envelope = TakeNextEnvelopeHolder();
  ASSERT_NE(envelope, nullptr);
  auto read_env = envelope->GetEnvelope(encrypter());
  EXPECT_EQ(read_env.batch_size(), 1);
  EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), 4);
}

TEST_F(HybridObservationStoreTest, AddRetrieveMultipleFullEnvelopes) {
  static const int num_envelopes = 5;
  static const int envelope_size = 4;
  for (int i = 0; i < num_envelopes * envelope_size; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100)) << "i=" << i;
  }

  for (int i = 0; i < num_envelopes; i++) {
    auto envelope = TakeNextEnvelopeHolder();
    ASSERT_NE(envelope, nullptr);
    auto read_env = envelope->GetEnvelope(encrypter());
    EXPECT_EQ(read_env.batch_size(), 1);
    EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), envelope_size);
  }
}

TEST_F(HybridObservationStoreTest, AddRetrieveMultipleFullEnvelopesWithNoFS) {
  auto fs = std::make_unique<util::MockFileSystem>();

  // Simulating a possible way for the file system failure to manifest.
  EXPECT_CALL(*fs, ListFiles(_)).Times(1).WillOnce(Return(statusor::Status::CANCELLED));
  EXPECT_CALL(*fs, MakeDirectory(_)).Times(1).WillOnce(Return(false));

  MakeStore(std::move(fs));

  static const int num_envelopes = 5;
  static const int envelope_size = 4;
  for (int i = 0; i < num_envelopes * envelope_size; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(100)) << "i=" << i;
  }

  for (int i = 0; i < num_envelopes; i++) {
    auto envelope = TakeNextEnvelopeHolder();
    ASSERT_NE(envelope, nullptr);
    auto read_env = envelope->GetEnvelope(encrypter());
    EXPECT_EQ(read_env.batch_size(), 1) << "i=" << i;
    EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), envelope_size) << "i=" << i;
  }
}

class NoWriteStreamBuf : public std::streambuf {
  std::streamsize xsputn(const char* /* s */, std::streamsize /* n */) override { throw ""; }
  int overflow(int /* c */) override { throw ""; }
};

class NoWriteOutputStream : public util::FileSystem::OutputStream {
 public:
  NoWriteOutputStream() : util::FileSystem::OutputStream(&buf_){};

  bool is_open() override { return true; }
  void close() override {}

 private:
  NoWriteStreamBuf buf_;
};

TEST_F(HybridObservationStoreTest, AddRetrieveMultipleFullEnvelopesWithFullFS) {
  auto fs = std::make_unique<util::MockFileSystem>();
  fs->DelegateToReal();

  {
    ::testing::InSequence seq;

    EXPECT_CALL(*fs, ListFiles(MatchesRegex(R"(/tmp/fos_test.*)"))).Times(3);
    EXPECT_CALL(*fs, FileSize(MatchesRegex(R"(/tmp/fos_test.*/in_progress.data)")));
    EXPECT_CALL(*fs, Ostream(MatchesRegex(R"(/tmp/fos_test.*/in_progress.data)")))
        .WillOnce(Return(ByMove(std::make_unique<NoWriteOutputStream>())));
    EXPECT_CALL(*fs, ListFiles(MatchesRegex(R"(/tmp/fos_test.*)")));
    EXPECT_CALL(*fs, FileSize(MatchesRegex(R"(/tmp/fos_test.*/in_progress.data)")));
    EXPECT_CALL(*fs, ListFiles(MatchesRegex(R"(/tmp/fos_test.*)")));
    EXPECT_CALL(*fs, Delete(MatchesRegex(R"(/tmp/fos_test.*)")));
  }

  MakeStore(std::move(fs));

  // Set the output block size to 1 to disable buffering.
  store_->SetOutputBlockSize(1);

  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(ObservationStore::kOk, AddObservation(kMaxBytesPerObservation));
  }

  auto envelope = TakeNextEnvelopeHolder();
  ASSERT_NE(envelope, nullptr);
  auto read_env = envelope->GetEnvelope(encrypter());
  EXPECT_EQ(read_env.batch_size(), 1);
  EXPECT_EQ(read_env.batch(0).encrypted_observation_size(), 4);
}

}  // namespace cobalt::observation_store
