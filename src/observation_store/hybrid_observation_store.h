// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_
#define COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_

#include "src/lib/util/file_system.h"
#include "src/observation_store/file_observation_store.h"
#include "src/observation_store/memory_observation_store.h"
#include "src/observation_store/observation_store.h"
#include "src/observation_store/observation_store_internal.pb.h"

namespace cobalt {
namespace observation_store {

class HybridObservationStore : public ObservationStore {
 public:
  HybridObservationStore(size_t max_bytes_per_observation, size_t max_bytes_per_envelope,
                         size_t max_bytes_total, std::unique_ptr<util::FileSystem> fs,
                         std::string root_directory, std::string name = "HybridObservationStore",
                         logger::LoggerInterface *internal_logger = nullptr);

  StoreStatus StoreObservation(std::unique_ptr<StoredObservation> message,
                               std::unique_ptr<ObservationMetadata> metadata) override;

 private:
  MemoryObservationStore mos_;
  FileObservationStore fos_;
};

}  // namespace observation_store
}  // namespace cobalt

#endif  // COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_
