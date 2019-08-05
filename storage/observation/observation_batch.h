// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_STORAGE_OBSERVATION_OBSERVATION_BATCH_H_
#define COBALT_STORAGE_OBSERVATION_OBSERVATION_BATCH_H_

#include "storage/observation/stored_observation.h"

namespace cobalt {
namespace storage {
namespace observation {

class ObservationBatch {
 public:
  ObservationBatch() = default;

  // When this ObservationBatch is deleted, the underlying data will be deleted.
  virtual ~ObservationBatch() = default;

  virtual const std::vector<std::unique_ptr<StoredObservation>> &GetObservations() = 0;

 private:
  ObservationBatch(const ObservationBatch &) = delete;
  ObservationBatch &operator=(const ObservationBatch &) = delete;
};

}  // namespace observation
}  // namespace storage
}  // namespace cobalt

#endif  // COBALT_STORAGE_OBSERVATION_OBSERVATION_BATCH_H_
