// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "./logging.h"
#include "encoder/memory_observation_store.h"

namespace cobalt {
namespace encoder {

MemoryObservationStore::MemoryObservationStore(size_t max_bytes_per_observation,
                                               size_t max_bytes_per_envelope,
                                               size_t max_bytes_total,
                                               size_t min_bytes_per_envelope)
    : ObservationStore(max_bytes_per_observation, max_bytes_per_envelope,
                       max_bytes_total, min_bytes_per_envelope),
      current_envelope_(
          new EnvelopeMaker(max_bytes_per_observation, max_bytes_per_envelope)),
      envelopes_to_send_size_(0) {}

ObservationStore::StoreStatus MemoryObservationStore::AddEncryptedObservation(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(envelope_mutex_);

  if (SizeLocked() > max_bytes_total()) {
    VLOG(1) << "Will not add to store, as it is full. (" << SizeLocked()
            << " > " << max_bytes_total() << ")";
    return kStoreFull;
  }

  auto status =
      current_envelope_->CanAddObservation(message.get(), metadata.get());

  if (status == kStoreFull) {
    VLOG(1) << "Current envelope would return kStoreFull. Swapping it out for "
               "a new EnvelopeMaker";
    auto old_envelope = NewEnvelopeMaker();
    current_envelope_.swap(old_envelope);
    AddEnvelopeToSend(std::move(old_envelope));
  }

  return current_envelope_->AddEncryptedObservation(std::move(message),
                                                    std::move(metadata));
}

std::unique_ptr<EnvelopeMaker> MemoryObservationStore::NewEnvelopeMaker() {
  return std::make_unique<EnvelopeMaker>(max_bytes_per_observation(),
                                         max_bytes_per_envelope());
}

std::unique_ptr<ObservationStore::EnvelopeHolder>
MemoryObservationStore::TakeOldestEnvelopeHolder() {
  auto retval = std::move(envelopes_to_send_.front());
  envelopes_to_send_.pop_front();
  if (retval->Size() > envelopes_to_send_size_) {
    envelopes_to_send_size_ = 0;
  } else {
    envelopes_to_send_size_ -= retval->Size();
  }
  return retval;
}
void MemoryObservationStore::AddEnvelopeToSend(
    std::unique_ptr<EnvelopeHolder> holder, bool back) {
  envelopes_to_send_size_ += holder->Size();
  if (back) {
    envelopes_to_send_.push_back(std::move(holder));
  } else {
    envelopes_to_send_.push_front(std::move(holder));
  }
}

std::unique_ptr<ObservationStore::EnvelopeHolder>
MemoryObservationStore::TakeNextEnvelopeHolder() {
  std::unique_lock<std::mutex> lock(envelope_mutex_);

  auto retval = TakeNextEnvelopeHolderLocked();
  VLOG(1) << "Taking: " << (retval->Size() / 40);
  return retval;
}

std::unique_ptr<ObservationStore::EnvelopeHolder>
MemoryObservationStore::TakeNextEnvelopeHolderLocked() {
  auto retval = NewEnvelopeMaker();
  size_t envelope_to_send_size = 0;
  while (!envelopes_to_send_.empty() &&
         (envelope_to_send_size == 0 ||
          (envelope_to_send_size + envelopes_to_send_.front()->Size() <=
           max_bytes_per_envelope()))) {
    retval->MergeWith(TakeOldestEnvelopeHolder());
    envelope_to_send_size = retval->Size();
  }

  if (envelope_to_send_size + current_envelope_->Size() <=
      max_bytes_per_envelope()) {
    auto old_envelope = NewEnvelopeMaker();
    current_envelope_.swap(old_envelope);
    retval->MergeWith(std::move(old_envelope));
  }

  return retval;
}

void MemoryObservationStore::ReturnEnvelopeHolder(
    std::unique_ptr<ObservationStore::EnvelopeHolder> envelope) {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  VLOG(1) << "Returning: " << (envelope->Size() / 40);
  AddEnvelopeToSend(std::move(envelope));
}

size_t MemoryObservationStore::Size() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return SizeLocked();
}

size_t MemoryObservationStore::SizeLocked() const {
  return current_envelope_->Size() + envelopes_to_send_size_;
}

size_t MemoryObservationStore::NextEnvelopeHolderSize() {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  auto next_env = TakeNextEnvelopeHolderLocked();
  auto next_size = next_env->Size();
  AddEnvelopeToSend(std::move(next_env), false);
  return next_size;
}

bool MemoryObservationStore::Empty() const {
  std::unique_lock<std::mutex> lock(envelope_mutex_);
  return current_envelope_->Empty() && envelopes_to_send_.empty();
}

}  // namespace encoder
}  // namespace cobalt
