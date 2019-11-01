// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "glog/logging.h"
#include "proto/tink.pb.h"
#include "src/lib/crypto_util/base64.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/lib/util/file_util.h"
#include "src/pb/encrypted_message.pb.h"
#include "src/pb/observation2.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

// Does some sanity-checking on the tink keys.

namespace {

// Directory in which the keys can be found.
const char* kKeysDir;

// Read the key from disk.
void ReadKey(const std::string& filename, std::string* key_bytes) {
  std::string path = kKeysDir + filename;
  auto key_bytes_result = cobalt::util::ReadNonEmptyTextFile(path);
  ASSERT_TRUE(key_bytes_result.ok());

  *key_bytes = key_bytes_result.ValueOrDie();
}

enum Purpose { SHUFFLER, ANALYZER };

void TestKey(const std::string& filename, Purpose expected_key_purpose,
             uint32_t expected_key_index) {
  std::string key_bytes;
  ReadKey(filename, &key_bytes);

  // Create the appropriate EncryptedMessageMaker.
  std::unique_ptr<cobalt::util::EncryptedMessageMaker> maker;
  switch (expected_key_purpose) {
    case SHUFFLER: {
      auto maker_result = cobalt::util::EncryptedMessageMaker::MakeForEnvelopes(key_bytes);
      ASSERT_TRUE(maker_result.ok()) << filename;
      maker = std::move(maker_result.ValueOrDie());
      break;
    }
    case ANALYZER: {
      auto maker_result = cobalt::util::EncryptedMessageMaker::MakeForObservations(key_bytes);
      ASSERT_TRUE(maker_result.ok()) << filename;
      maker = std::move(maker_result.ValueOrDie());
      break;
    }
  }

  // Encrypt some non-empty proto.
  cobalt::Observation2 observation;
  observation.set_random_id("random id");

  cobalt::EncryptedMessage encrypted_message;
  ASSERT_TRUE(maker->Encrypt(observation, &encrypted_message)) << filename;

  EXPECT_EQ(encrypted_message.key_index(), expected_key_index);
}

TEST(KeysTests, BasicTest) {
  TestKey("shuffler_public.cobalt_key", SHUFFLER, 5);
  TestKey("analyzer_public.cobalt_key", ANALYZER, 6);
  TestKey("shuffler_prod_public.cobalt_key", SHUFFLER, 3);
  TestKey("analyzer_prod_public.cobalt_key", ANALYZER, 4);
}

}  // namespace

int main(int argc, char* argv[]) {
  // Compute the path where keys are stored in the output directory.
  std::string path(argv[0]);
  auto slash = path.find_last_of('/');
  CHECK(slash != std::string::npos);
  path = path.substr(0, slash) + "/keys/";
  kKeysDir = path.c_str();

  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
