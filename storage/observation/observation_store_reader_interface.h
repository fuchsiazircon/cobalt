// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_STORAGE_OBSERVATION_OBSERVATION_STORE_READER_INTERFACE_H_
#define COBALT_STORAGE_OBSERVATION_OBSERVATION_STORE_READER_INTERFACE_H_

#include <memory>
#include <vector>

#include "storage/observation/observation_batch.h"

namespace cobalt {
namespace storage {
namespace observation {

class ObservationStoreReaderInterface {
 public:
  virtual std::unique_ptr<ObservationBatch> TakeNextBatch() = 0;
  virtual void ReturnBatch(std::unique_ptr<ObservationBatch> batch) = 0;
};

}  // namespace observation
}  // namespace storage
}  // namespace cobalt

#endif  // COBALT_STORAGE_OBSERVATION_OBSERVATION_STORE_READER_INTERFACE_H_
