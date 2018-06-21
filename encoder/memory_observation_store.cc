// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "./logging.h"
#include "encoder/memory_observation_store.h"

namespace cobalt {
namespace encoder {

MemoryObservationStore::MemoryObservationStore(
    EncryptionManager* encryption_manager, size_t max_bytes_per_observation,
    size_t max_bytes_per_envelope, size_t max_bytes_total,
    size_t min_bytes_per_envelope)
    : ObservationStore(encryption_manager, max_bytes_per_observation,
                       max_bytes_per_envelope, max_bytes_total,
                       min_bytes_per_envelope),
      current_envelope_(new EnvelopeMaker(encryption_manager,
                                          max_bytes_per_observation,
                                          max_bytes_per_envelope)) {}

ObservationStore::StoreStatus MemoryObservationStore::StoreMessageAndMetadata(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(envelope_mutex_);

  auto status = current_envelope_->AddEncryptedObservation(std::move(message),
                                                           std::move(metadata));

  LOG(INFO) << "Envelope Added, Size: " << SizeLocked();

  /*if (current_envelope_->Size() >= max_bytes_per_envelope()) {
    auto retval = GetNewEnvelopeMaker();
    current_envelope_.swap(retval);
    envelopes_to_send_.emplace_front(std::move(retval));
  }*/

  return status;
}

std::unique_ptr<EnvelopeMaker> MemoryObservationStore::GetNewEnvelopeMaker() {
  return std::make_unique<EnvelopeMaker>(encryption_manager_,
                                         max_bytes_per_observation(),
                                         max_bytes_per_envelope());
}

std::unique_ptr<ObservationStore::EnvelopeContainer>
MemoryObservationStore::GetEnvelopeContainer() {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  auto retval = GetNewEnvelopeMaker();
  current_envelope_.swap(retval);

  size_t envelope_to_send_size = retval->Size();
  while (!envelopes_to_send_.empty() &&
         envelope_to_send_size + envelopes_to_send_.front()->Size() <=
             max_bytes_per_envelope()) {
    std::unique_ptr<EnvelopeContainer> next =
        std::move(envelopes_to_send_.front());
    envelopes_to_send_.pop_front();
    retval->MergeOutOf(next.get());
    envelope_to_send_size = retval->Size();
  }

  LOG(INFO) << "Returning EnvelopeContainer with Size: " << retval->Size();
  return retval;
}

void MemoryObservationStore::ReturnEnvelopes(
    std::deque<std::unique_ptr<ObservationStore::EnvelopeContainer>>
        envelopes) {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  envelopes_to_send_.insert(envelopes_to_send_.begin(),
                            std::make_move_iterator(envelopes.begin()),
                            std::make_move_iterator(envelopes.end()));

  LOG(INFO) << "Some Envelopes Returned. Size: " << SizeLocked();
}

size_t MemoryObservationStore::Size() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return SizeLocked();
}

size_t MemoryObservationStore::SizeLocked() const {
  size_t total_size = current_envelope_->Size();
  for (const auto& e : envelopes_to_send_) {
    total_size += e->Size();
  }
  return total_size;
}

size_t MemoryObservationStore::NewestEnvelopeSize() const {
  return current_envelope_->Size();
}

bool MemoryObservationStore::Empty() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return current_envelope_->Empty() && envelopes_to_send_.empty();
}

}  // namespace encoder
}  // namespace cobalt
