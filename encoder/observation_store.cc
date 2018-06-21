// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "./logging.h"
#include "encoder/observation_store.h"

namespace cobalt {
namespace encoder {

ObservationStore::ObservationStore(size_t max_bytes_per_observation,
                                   size_t max_bytes_per_envelope,
                                   size_t max_bytes_total,
                                   size_t min_bytes_per_envelope)
    : max_bytes_per_observation_(max_bytes_per_observation),
      max_bytes_per_envelope_(max_bytes_per_envelope),
      max_bytes_total_(max_bytes_total),
      min_bytes_per_envelope_(min_bytes_per_envelope) {
  CHECK_LE(max_bytes_per_observation_, max_bytes_per_envelope_);
  CHECK_LE(max_bytes_per_envelope_, max_bytes_total_);
  CHECK_LE(min_bytes_per_envelope_, max_bytes_per_envelope_);
}

ObservationStore::StoreStatus ObservationStore::AddEncryptedObservation(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  auto status =
      StoreEncryptedObservation(std::move(message), std::move(metadata));
  if (on_observations_added_callback_ != nullptr) {
    on_observations_added_callback_();
  }
  return status;
}

}  // namespace encoder
}  // namespace cobalt
