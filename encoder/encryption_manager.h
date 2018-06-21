// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_ENCRYPTION_MANAGER_H_
#define COBALT_ENCODER_ENCRYPTION_MANAGER_H_

#include <string>

#include "util/encrypted_message_util.h"

namespace cobalt {
namespace encoder {

// EncryptionManager is used by the ObservationStore(s) to encrypt protocol
// buffers before sending them to the Shuffler and the Analyzer. It is also used
// in testing.
class EncryptionManager {
 public:
  EncryptionManager(std::string analyzer_public_key_pem,
                    EncryptedMessage::EncryptionScheme analyzer_scheme,
                    std::string shuffler_public_key_pem,
                    EncryptedMessage::EncryptionScheme shuffler_scheme);

  EncryptionManager() = delete;
  EncryptionManager(const EncryptionManager&) = delete;
  EncryptionManager& operator=(const EncryptionManager&) = delete;

  // Encrypts a message using the public key and scheme for the analyzer.
  bool EncryptToAnalyzer(const google::protobuf::MessageLite& message,
                         EncryptedMessage* encrypted_message);

  // Encrypts a message using the public key and scheme for the shuffler.
  bool EncryptToShuffler(const google::protobuf::MessageLite& message,
                         EncryptedMessage* encrypted_message);

 private:
  util::EncryptedMessageMaker encrypt_to_analyzer_;
  util::EncryptedMessageMaker encrypt_to_shuffler_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_ENCRYPTION_MANAGER_H_
