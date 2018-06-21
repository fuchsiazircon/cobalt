// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "encoder/memory_observation_store.h"

namespace cobalt {
namespace encoder {

MemoryObservationStore::MemoryObservationStore(
    EncryptionManager *encryption_manager, size_t max_bytes_per_observation,
    size_t max_bytes_per_envelope, size_t max_bytes_total)
    : ObservationStore(encryption_manager, max_bytes_per_observation,
                       max_bytes_per_envelope, max_bytes_total),
      current_envelope_(new EnvelopeMaker(encryption_manager,
                                          max_bytes_per_observation,
                                          max_bytes_per_envelope)) {}

ObservationStore::StoreStatus MemoryObservationStore::StoreMessageAndMetadata(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(envelope_mutex_);

  switch (current_envelope_->AddEncryptedObservation(std::move(message),
                                                     std::move(metadata))) {
    case EnvelopeMaker::kOk:
      return kOk;
    case EnvelopeMaker::kObservationTooBig:
      return kObservationTooBig;
    case EnvelopeMaker::kEnvelopeFull:
      return kStoreFull;
  }
}

std::unique_ptr<ObservationStore::EnvelopeRef>
MemoryObservationStore::GetEnvelope() {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  auto retval = std::make_unique<EnvelopeMaker>(encryption_manager_,
                                                max_bytes_per_observation(),
                                                max_bytes_per_envelope());
  current_envelope_.swap(retval);
  return retval;
}

size_t MemoryObservationStore::Size() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return current_envelope_->Size();
}

bool MemoryObservationStore::Empty() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return current_envelope_->Empty();
}

}  // namespace encoder
}  // namespace cobalt
