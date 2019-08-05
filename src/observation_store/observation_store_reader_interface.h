// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_OBSERVATION_STORE_OBSERVATION_STORE_READER_INTERFACE_H_
#define COBALT_SRC_OBSERVATION_STORE_OBSERVATION_STORE_READER_INTERFACE_H_

#include <memory>
#include <vector>

#include "src/observation_store/batched_observations.h"

namespace cobalt {
namespace storage {
namespace observation {

class ObservationStoreReaderInterface {
 public:
  virtual std::unique_ptr<BatchedObservations> TakeNextBatch() = 0;
  virtual void ReturnBatch(std::unique_ptr<BatchedObservations> batch) = 0;
};

}  // namespace observation
}  // namespace storage
}  // namespace cobalt

#endif  // COBALT_SRC_OBSERVATION_STORE_OBSERVATION_STORE_READER_INTERFACE_H_
