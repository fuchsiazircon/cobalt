// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_STORE_H_
#define COBALT_ENCODER_OBSERVATION_STORE_H_

#include <memory>
#include "./observation.pb.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace encoder {

class ObservationStore {
 public:
  class EnvelopeStatus {
   public:
    // EnvelopeStatus(ObservationStore* store) : store_(store) {}
    virtual ~EnvelopeStatus() {}

   private:
    // EnvelopeStatus() = delete;
    EnvelopeStatus(const EnvelopeStatus&) = delete;
    EnvelopeStatus& operator=(const EnvelopeStatus&) = delete;

    // ObservationStore* store_;
  };

  ObservationStore(util::EncryptedMessageMaker encrypt_to_analyzer,
                   util::EncryptedMessageMaker encrypt_to_shuffler);

  virtual ~ObservationStore() {}

  enum StoreStatus {
    // AddObservation() succeeded.
    kOk = 0,

    // The Observation was not added to the Envelope because it is too big.
    kObservationTooBig,

    // The observation was not added to the store because the it is full. The
    // Observation itself is not too big to be added otherwise.
    kStoreFull,

    // The Observation was not added to the Envelope because the encryption
    // failed.
    kEncryptionFailed
  };

  StoreStatus AddObservation(const Observation& observation,
                             std::unique_ptr<ObservationMetadata> metadata);

  virtual StoreStatus StoreMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) = 0;

  virtual std::unique_ptr<EnvelopeStatus> GetEnvelope(Envelope* envelope) = 0;

  // Reads an envelope out of the store. Upon success a non-zero void* will be
  // returned. This pointer must be passed into DeleteEnvelope once the data is
  // no longer needed.
  std::unique_ptr<EnvelopeStatus> MakeEncryptedEnvelope(
      EncryptedMessage* encrypted_message);

  // Returns an approximation to the size of the Envelope in bytes. This
  // value is the sum of the sizes of the serialized, encrypted Observations
  // contained in the Envelope. But the size of the EncryptedMessage
  // produced by the method MakeEncryptedEnvelope() may be somewhat larger
  // than this because the Envelope itself may be encrypted to the Shuffler.
  virtual size_t Size() const = 0;

  virtual bool Empty() const = 0;

 private:
  util::EncryptedMessageMaker encrypt_to_analyzer_;
  util::EncryptedMessageMaker encrypt_to_shuffler_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_H_
