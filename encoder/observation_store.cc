// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "encoder/observation_store.h"
#include "./logging.h"

namespace cobalt {
namespace encoder {

ObservationStore::ObservationStore(
    util::EncryptedMessageMaker encrypt_to_analyzer,
    util::EncryptedMessageMaker encrypt_to_shuffler)
    : encrypt_to_analyzer_(std::move(encrypt_to_analyzer)),
      encrypt_to_shuffler_(std::move(encrypt_to_shuffler)) {}

ObservationStore::StoreStatus ObservationStore::AddObservation(
    const Observation &observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_ptr<EncryptedMessage> encrypted_message;
  if (!encrypt_to_analyzer_.Encrypt(observation, encrypted_message.get())) {
    VLOG(1) << "ERROR: Encryption of Observations failed! Observation not "
               "added to batch.";
    return kEncryptionFailed;
  }
  return StoreMessageAndMetadata(std::move(encrypted_message),
                                 std::move(metadata));
}

std::unique_ptr<ObservationStore::EnvelopeStatus>
ObservationStore::MakeEncryptedEnvelope(EncryptedMessage *encrypted_message) {
  Envelope envelope;
  auto status = GetEnvelope(&envelope);
  if (!encrypt_to_shuffler_.Encrypt(envelope, encrypted_message)) {
    VLOG(1) << "ERROR: Encryption of Envelope to the Shuffler failed!";
    return nullptr;
  }
  return status;
}

}  // namespace encoder
}  // namespace cobalt
