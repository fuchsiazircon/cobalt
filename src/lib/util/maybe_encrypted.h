// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_MAYBE_ENCRYPTED_H_
#define COBALT_SRC_LIB_UTIL_MAYBE_ENCRYPTED_H_

#include <memory>
#include <optional>

#include "src/lib/util/encrypted_message_util.h"

namespace cobalt {
namespace util {

template <class Message>
class MaybeEncrypted {
 public:
  explicit MaybeEncrypted(std::unique_ptr<EncryptedMessage> encrypted)
      : encrypted_(std::move(encrypted)) {}

  explicit MaybeEncrypted(std::unique_ptr<Message> unencrypted)
      : unencrypted_(std::move(unencrypted)) {}

  bool Encrypt(util::EncryptedMessageMaker *encrypter) {
    if (!encrypted_) {
      encrypted_ = std::make_unique<EncryptedMessage>();
      if (!encrypter->Encrypt(*unencrypted_, encrypted_.get())) {
        encrypted_ = nullptr;
        return false;
      }
      unencrypted_ = nullptr;
    }
    return true;
  }

  const EncryptedMessage *GetEncrypted(util::EncryptedMessageMaker *encrypter) {
    if (!Encrypt(encrypter)) {
      return nullptr;
    }
    return encrypted_.get();
  }

  std::unique_ptr<Message> take_unencrypted() { return std::move(unencrypted_); }
  std::unique_ptr<EncryptedMessage> take_encrypted() { return std::move(encrypted_); }

 private:
  std::unique_ptr<Message> unencrypted_;
  std::unique_ptr<EncryptedMessage> encrypted_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_SRC_LIB_UTIL_MAYBE_ENCRYPTED_H_
