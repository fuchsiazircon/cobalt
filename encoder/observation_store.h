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

    // The Observation was not added to the Envelope because it is
    // too big.
    kObservationTooBig,

    // The Observation was not added to the Envelope because the
    // envelope is full. The Observation itself is not too big
    // to be added otherwise.
    kEnvelopeFull,

    // The Observation was not added to the Envelope because the encryption
    // failed.
    kEncryptionFailed,
  };

  virtual StoreStatus AddObservation(
      const Observation& observation,
      std::unique_ptr<ObservationMetadata> metadata) = 0;

  // RawObservationBatch holds an ObservationMetadata and a list of
  // Observations.
  struct RawObservationBatch {
    std::unique_ptr<ObservationMetadata> metadata;
    std::vector<std::unique_ptr<Observation>> observations;
  };

  // Populates |*encrypted_message| with the encryption of the current
  // value of the Envelope. Returns true for success or false for failure.
  bool GetEncryptedEnvelope(size_t EncryptedMessage* encrypted_message) const =
      0;

  // Returns an approximation to the size of the Envelope in bytes. This value
  // is the sum of the sizes of the serialized, encrypted Observations contained
  // in the Envelope. But the size of the EncryptedMessage produced by the
  // method MakeEncryptedEnvelope() may be somewhat larger than this because
  // the Envelope itself may be encrypted to the Shuffler.
  size_t Size() = 0;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_H_
