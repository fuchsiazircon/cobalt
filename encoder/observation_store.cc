// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "./logging.h"
#include "encoder/observation_store.h"

namespace cobalt {
namespace encoder {

ObservationStore::ObservationStore(EncryptionManager *encryption_manager,
                                   size_t max_bytes_per_observation,
                                   size_t max_bytes_per_envelope,
                                   size_t max_bytes_total,
                                   size_t min_bytes_per_envelope)
    : encryption_manager_(encryption_manager),
      max_bytes_per_observation_(max_bytes_per_observation),
      max_bytes_per_envelope_(max_bytes_per_envelope),
      max_bytes_total_(max_bytes_total),
      min_bytes_per_envelope_(min_bytes_per_envelope) {
  CHECK_LE(max_bytes_per_observation_, max_bytes_per_envelope_);
  CHECK_LE(max_bytes_per_envelope_, max_bytes_total_);
  CHECK_LE(min_bytes_per_envelope_, max_bytes_per_envelope_);
}

ObservationStore::StoreStatus ObservationStore::AddObservation(
    const Observation &observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(mutex_);
  auto encrypted_message = std::make_unique<EncryptedMessage>();
  if (!encryption_manager_->EncryptToAnalyzer(observation,
                                              encrypted_message.get())) {
    VLOG(1) << "ERROR: Encryption of Observations failed! Observation not "
               "added to batch.";
    return kEncryptionFailed;
  }
  return StoreMessageAndMetadata(std::move(encrypted_message),
                                 std::move(metadata));
}

std::vector<std::unique_ptr<ObservationStore::EnvelopeContainer>>
ObservationStore::GetAllEnvelopeContainers() {
  std::unique_lock<std::mutex> lock(mutex_);

  std::vector<std::unique_ptr<EnvelopeContainer>> all_envelopes;
  while (!Empty()) {
    auto env = GetEnvelopeContainer();
    if (!all_envelopes.empty() && env->Size() < min_bytes_per_envelope()) {
      std::deque<std::unique_ptr<EnvelopeContainer>> envelope;
      envelope.push_back(std::move(env));
      ReturnEnvelopes(std::move(envelope));
    }
    all_envelopes.push_back(std::move(env));
  }
  return all_envelopes;
}

ObservationStore::EnvelopeContainer::EnvelopeContainer(
    EncryptionManager *encryption_manager)
    : encryption_manager_(encryption_manager) {}

ObservationStore::EnvelopeContainer::~EnvelopeContainer() {}

bool ObservationStore::EnvelopeContainer::MakeEncryptedEnvelope(
    EncryptedMessage *encrypted_message) {
  if (!encryption_manager_->EncryptToShuffler(ReadEnvelope(),
                                              encrypted_message)) {
    VLOG(1) << "ERROR: Encryption of Envelope to the Shuffler failed!";
    return false;
  }
  return true;
}

}  // namespace encoder
}  // namespace cobalt
