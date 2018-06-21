
// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "encoder/encryption_manager.h"

namespace cobalt {
namespace encoder {

EncryptionManager::EncryptionManager(
    std::string analyzer_public_key_pem,
    EncryptedMessage::EncryptionScheme analyzer_scheme,
    std::string shuffler_public_key_pem,
    EncryptedMessage::EncryptionScheme shuffler_scheme)
    : encrypt_to_analyzer_(analyzer_public_key_pem, analyzer_scheme),
      encrypt_to_shuffler_(shuffler_public_key_pem, shuffler_scheme) {}

bool EncryptionManager::EncryptToAnalyzer(
    const google::protobuf::MessageLite& message,
    EncryptedMessage* encrypted_message) {
  return encrypt_to_analyzer_.Encrypt(message, encrypted_message);
}

bool EncryptionManager::EncryptToShuffler(
    const google::protobuf::MessageLite& message,
    EncryptedMessage* encrypted_message) {
  return encrypt_to_shuffler_.Encrypt(message, encrypted_message);
}

}  // namespace encoder
}  // namespace cobalt
