// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_STORE_H_
#define COBALT_ENCODER_OBSERVATION_STORE_H_

#include <memory>
#include "./observation.pb.h"

namespace cobalt {
namespace encoder {

class ObservationStore {
 public:
  virtual ~ObservationStore() {}

  enum StoreStatus {
    // AddObservation() succeeded.
    kOk = 0,

    // The Observation was not added to the Envelope because it is too big.
    kObservationTooBig,

    // The observation was not added to the store because the it is full. The
    // Observation itself is not too big to be added otherwise.
    kStoreFull,
  };

  virtual StoreStatus StoreMessageAndMetadata(
      const EncryptedMessage& message,
      std::unique_ptr<ObservationMetadata> metadata) = 0;

  // Reads an envelope out of the store. Upon success a non-zero void* will be
  // returned. This pointer must be passed into DeleteEnvelope once the data is
  // no longer needed.
  virtual void* GetEnvelope(Envelope* envelope) = 0;

  // Deletes the data from the store that is associated with |handle|. This
  // handle is the same value that was returned from GetEnvelope.
  virtual void DeleteEnvelope(void* handle) = 0;

  // Returns an approximation to the size of the Envelope in bytes. This
  // value is the sum of the sizes of the serialized, encrypted Observations
  // contained in the Envelope. But the size of the EncryptedMessage
  // produced by the method MakeEncryptedEnvelope() may be somewhat larger
  // than this because the Envelope itself may be encrypted to the Shuffler.
  virtual size_t Size() = 0;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_H_
