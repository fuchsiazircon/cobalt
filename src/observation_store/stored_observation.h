// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_OBSERVATION_STORE_STORED_OBSERVATION_H_
#define COBALT_SRC_OBSERVATION_STORE_STORED_OBSERVATION_H_

#include <memory>
#include <vector>

#include "src/lib/util/maybe_encrypted.h"
#include "src/pb/observation2.pb.h"
#include "src/pb/observation_batch.pb.h"

namespace cobalt {
namespace storage {
namespace observation {

class StoredObservation {
 public:
  StoredObservation(std::unique_ptr<ObservationMetadata> metadata,
                    std::unique_ptr<util::MaybeEncrypted<Observation2>> observation)
      : metadata_(std::move(metadata)), observation_(std::move(observation)) {}

  StoredObservation(std::unique_ptr<ObservationMetadata> metadata,
                    std::unique_ptr<EncryptedMessage> encrypted_observation)
      : StoredObservation(std::move(metadata), std::make_unique<util::MaybeEncrypted<Observation2>>(
                                                   std::move(encrypted_observation))) {}

  StoredObservation(std::unique_ptr<ObservationMetadata> metadata,
                    std::unique_ptr<Observation2> observation)
      : StoredObservation(std::move(metadata), std::make_unique<util::MaybeEncrypted<Observation2>>(
                                                   std::move(observation))) {}

  bool Encrypt(util::EncryptedMessageMaker* encrypter) { return observation_->Encrypt(encrypter); }
  const EncryptedMessage* EncryptedObservation(util::EncryptedMessageMaker* encrypter) {
    return observation_->GetEncrypted(encrypter);
  }
  const ObservationMetadata& metadata() { return *metadata_; }

 private:
  std::unique_ptr<ObservationMetadata> metadata_;
  std::unique_ptr<util::MaybeEncrypted<Observation2>> observation_;
};

}  // namespace observation
}  // namespace storage
}  // namespace cobalt

#endif  // COBALT_SRC_OBSERVATION_STORE_STORED_OBSERVATION_H_
