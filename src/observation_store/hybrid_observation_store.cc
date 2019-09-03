// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/observation_store/hybrid_observation_store.h"

#include "src/observation_store/observation_store_internal.pb.h"
#include "src/pb/observation_batch.pb.h"

namespace cobalt {
namespace observation_store {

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
  return mos_.StoreObservation(std::move(message), std::move(metadata));
}

}  // namespace observation_store
}  // namespace cobalt
