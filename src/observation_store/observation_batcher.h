// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_OBSERVATION_STORE_OBSERVATION_BATCHER_H_
#define COBALT_SRC_OBSERVATION_STORE_OBSERVATION_BATCHER_H_

#include "src/observation_store/observation_store_internal.pb.h"
#include "src/pb/envelope.pb.h"

namespace cobalt {
namespace storage {
namespace observation {

class BatchedObservations {
 public:
  BatchedObservations() = default;

  // When this BatchedObservations is deleted, the underlying data will be deleted.
  virtual ~BatchedObservations() = default;

  // Reads a const reference to the Envelope owned by this BatchedObservations. This is not
  // necessarily a cheap operation and may involve reading from disk or encrypting observations.
  virtual const Envelope &GetEnvelope(util::EncryptedMessageMaker *encrypter) = 0;

 private:
  BatchedObservations(const BatchedObservations &) = delete;
  BatchedObservations &operator=(const BatchedObservations &) = delete;
};

}  // namespace observation
}  // namespace storage
}  // namespace cobalt

#endif  // COBALT_SRC_OBSERVATION_STORE_OBSERVATION_BATCHER_H_
