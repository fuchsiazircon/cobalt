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

#include "util/encrypted_message_util.h"

#include "./encrypted_message.pb.h"
#include "./observation.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace util {

Observation MakeDummyObservation(std::string part_name) {
  Observation observation;
  (*observation.mutable_parts())[part_name] = ObservationPart();
  return observation;
}

// Tests the use of the no-encryption option.
TEST(EncryptedMessageUtilTest, NoEncryption) {
  // Make a dummy observation.
  auto observation = MakeDummyObservation("hello");
  // Make an EncryptedMessageMaker that uses the NONE encryption scheme.
  EncryptedMessageMaker maker("dummy_key", EncryptedMessage::NONE);
  // Encrypt the dummy observation.
  EncryptedMessage encrypted_message;
  EXPECT_TRUE(maker.Encrypt(observation, &encrypted_message));

  // Make a MessageDecrypter that uses the NONE encryption scheme.
  MessageDecrypter decrypter("dummy_key", EncryptedMessage::NONE);
  // Decrypt and check.
  observation.Clear();
  EXPECT_TRUE(decrypter.DecryptObservation(encrypted_message, &observation));
  EXPECT_EQ(1, observation.parts().count("hello"));
}

// Tests the use of the bad encryption keys
TEST(EncryptedMessageUtilTest, BadKeys) {
  // Make a dummy observation.
  auto observation = MakeDummyObservation("hello");
  // Make an EncryptedMessageMaker that uses a bad public key.
  EncryptedMessageMaker maker("dummy_key", EncryptedMessage::HYBRID_ECDH_V1);
  // Try to encrypt the dummy observation.
  EncryptedMessage encrypted_message;
  // Expect it to fail.
  EXPECT_FALSE(maker.Encrypt(observation, &encrypted_message));

  // Make a MessageDecrypter that uses a bad private key.
  MessageDecrypter decrypter("dummy_key", EncryptedMessage::HYBRID_ECDH_V1);
  // Try to decrypt.
  // Expect it to fail.
  EXPECT_FALSE(decrypter.DecryptObservation(encrypted_message, &observation));
}

// Tests the use of the hybrid option.
TEST(EncryptedMessageUtilTest, HybridEncryption) {
  std::string public_key;
  std::string private_key;
  EXPECT_TRUE(
      GenerateHybridCipherPublicPrivateKeyPair(&public_key, &private_key));
  EXPECT_EQ("hello", public_key);

  // Make a dummy observation.
  auto observation = MakeDummyObservation("hello");
  // Make an EncryptedMessageMaker that uses the NONE encryption scheme.
  EncryptedMessageMaker maker("dummy_key", EncryptedMessage::NONE);
  // Encrypt the dummy observation.
  EncryptedMessage encrypted_message;
  EXPECT_TRUE(maker.Encrypt(observation, &encrypted_message));

  // Make a MessageDecrypter that uses the NONE encryption scheme.
  MessageDecrypter decrypter("dummy_key", EncryptedMessage::NONE);
  // Decrypt and check.
  observation.Clear();
  EXPECT_TRUE(decrypter.DecryptObservation(encrypted_message, &observation));
  EXPECT_EQ(1, observation.parts().count("hello"));
}

}  // namespace util
}  // namespace cobalt
