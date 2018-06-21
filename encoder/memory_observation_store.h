// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_
#define COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_

#include <memory>

#include "encoder/encryption_manager.h"
#include "encoder/envelope_maker.h"
#include "encoder/observation_store.h"

namespace cobalt {
namespace encoder {

// MemoryObservationStore is a very basic store that wraps around EnvelopeMaker
// to construct envelopes in-memory.
class MemoryObservationStore : public ObservationStore {
 public:
  MemoryObservationStore(EncryptionManager *encryption_manager,
                         size_t max_bytes_each_observation,
                         size_t max_num_bytes);

  StoreStatus StoreMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) override;
  std::unique_ptr<EnvelopeRef> GetEnvelope() override;
  size_t Size() const override;
  bool Empty() const override;

 private:
  const size_t max_bytes_each_observation_;
  const size_t max_num_bytes_;

  mutable std::mutex envelope_mutex_;
  std::unique_ptr<EnvelopeMaker> current_envelope_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_
