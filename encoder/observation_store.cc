// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "encoder/observation_store.h"
#include "./logging.h"

namespace cobalt {
namespace encoder {

ObservationStore::ObservationStore(
    const std::string &analyzer_public_key_pem,
    EncryptedMessage::EncryptionScheme analyzer_scheme)
    : encrypt_to_analyzer_(analyzer_public_key_pem, analyzer_scheme) {}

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

ObservationStore::EnvelopeRef::EnvelopeRef(
    const std::string &shuffler_public_key_pem,
    EncryptedMessage::EncryptionScheme shuffler_scheme)
    : encrypt_to_shuffler_(shuffler_public_key_pem, shuffler_scheme) {}

ObservationStore::EnvelopeRef::~EnvelopeRef() {}

bool ObservationStore::EnvelopeRef::MakeEncryptedEnvelope(
    EncryptedMessage *encrypted_message) {
  if (!encrypt_to_shuffler_.Encrypt(ReadEnvelope(), encrypted_message)) {
    VLOG(1) << "ERROR: Encryption of Envelope to the Shuffler failed!";
    return false;
  }
  return true;
}

}  // namespace encoder
}  // namespace cobalt
