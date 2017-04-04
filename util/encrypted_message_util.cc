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
#include "google/protobuf/message_lite.h"
#include "util/crypto_util/cipher.h"

namespace cobalt {
namespace util {

using ::cobalt::crypto::byte;
using ::cobalt::crypto::HybridCipher;

bool GenerateHybridCipherPublicPrivateKeyPair(std::string* public_key,
                                              std::string* private_key) {
  if (!public_key || !private_key) {
    return false;
  }
  public_key->resize(HybridCipher::PUBLIC_KEY_SIZE);
  private_key->resize(HybridCipher::PRIVATE_KEY_SIZE);
  return HybridCipher::GenerateKeyPair((byte*)public_key->data(),
                                       (byte*)private_key->data());
}

EncryptedMessageMaker::EncryptedMessageMaker(
    const std::string& public_key, EncryptedMessage::EncryptionScheme scheme)
    : cipher_(new HybridCipher()), encryption_scheme_(scheme) {
  if (public_key.size() != HybridCipher::PUBLIC_KEY_SIZE) {
    cipher_.reset();
    return;
  }
  if (!cipher_->set_public_key((const byte*)public_key.data())) {
    cipher_.reset();
    return;
  }
}

bool EncryptedMessageMaker::Encrypt(
    const google::protobuf::MessageLite& message,
    EncryptedMessage* encrypted_message) const {
  if (!encrypted_message) {
    return false;
  }

  std::string serialized_message;
  message.SerializeToString(&serialized_message);

  if (encryption_scheme_ == EncryptedMessage::NONE) {
    encrypted_message->set_scheme(EncryptedMessage::NONE);
    encrypted_message->set_ciphertext(serialized_message);
    return true;
  }

  if (!cipher_) {
    return false;
  }

  std::vector<byte> ciphertext;
  if (!cipher_->Encrypt((const byte*)serialized_message.data(),
                        serialized_message.size(), &ciphertext)) {
    return false;
  }
  encrypted_message->set_scheme(EncryptedMessage::HYBRID_ECDH_V1);
  encrypted_message->set_allocated_ciphertext(
      new std::string((const char*)ciphertext.data(), ciphertext.size()));
  return true;
}

MessageDecrypter::MessageDecrypter(const std::string& private_key,
                                   EncryptedMessage::EncryptionScheme scheme)
    : cipher_(new HybridCipher()), encryption_scheme_(scheme) {}

bool MessageDecrypter::DecryptObservation(
    const EncryptedMessage& encrypted_message, Observation* observation) const {
  if (!observation) {
    return false;
  }

  if (encryption_scheme_ == EncryptedMessage::NONE) {
    if (!observation->ParseFromString(encrypted_message.ciphertext())) {
      return false;
    }
    return true;
  }

  if (!cipher_) {
    return false;
  }

  std::vector<byte> ptext;
  if (!cipher_->Decrypt((const byte*)encrypted_message.ciphertext().data(),
                        encrypted_message.ciphertext().size(), &ptext)) {
    return false;
  }
  std::string serialized_observation((const char*)ptext.data(), ptext.size());
  if (!observation->ParseFromString(serialized_observation)) {
    return false;
  }
  return true;
}

}  // namespace util
}  // namespace cobalt
