// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_
#define COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_

#include "src/observation_store/observation_store.h"

namespace cobalt {
namespace observation_store {

class HybridObservationStore : public ObservationStore {
  StoreStatus StoreObservation(
      std::unique_ptr<::cobalt::observation_store::StoredObservation> message,
      std::unique_ptr<ObservationMetadata> metadata) override;
}

}  // namespace observation_store
}  // namespace cobalt

#endif  // COBALT_SRC_OBSERVATION_STORE_HYBRID_OBSERVATION_STORE_H_
