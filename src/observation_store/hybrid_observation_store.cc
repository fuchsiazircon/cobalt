// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/observation_store/hybrid_observation_store.h"

#include "src/observation_store/observation_store.h"
#include "src/observation_store/observation_store_internal.pb.h"
#include "src/pb/observation_batch.pb.h"

namespace cobalt::observation_store {

HybridObservationStore::HybridObservationStore(size_t max_bytes_per_observation,
                                               size_t max_bytes_per_envelope,
                                               size_t max_bytes_total,
                                               std::unique_ptr<util::FileSystem> fs,
                                               std::string root_directory, std::string name,
                                               logger::LoggerInterface *internal_logger)
    : ObservationStore(max_bytes_per_observation, max_bytes_per_envelope, max_bytes_total),
      mos_(max_bytes_per_observation, max_bytes_per_envelope, max_bytes_total, internal_logger),
      fos_(max_bytes_per_observation, max_bytes_per_envelope, max_bytes_total, std::move(fs),
           std::move(root_directory), std::move(name), internal_logger) {}

ObservationStore::StoreStatus HybridObservationStore::StoreObservation(
    std::unique_ptr<StoredObservation> message, std::unique_ptr<ObservationMetadata> metadata) {
  auto file_store_result = fos_.StoreObservation(*message, *metadata);

  if (file_store_result == ObservationStore::StoreStatus::kWriteFailed) {
    return mos_.StoreObservation(std::move(message), std::move(metadata));
  }

  return file_store_result;
}

std::unique_ptr<ObservationStore::EnvelopeHolder> HybridObservationStore::TakeNextEnvelopeHolder() {
  auto file_env = fos_.TakeNextEnvelopeHolder();
  if (file_env != nullptr) {
    return file_env;
  }

  return mos_.TakeNextEnvelopeHolder();
}

void HybridObservationStore::ReturnEnvelopeHolder(
    std::unique_ptr<ObservationStore::EnvelopeHolder> envelope) {}

}  // namespace cobalt::observation_store
