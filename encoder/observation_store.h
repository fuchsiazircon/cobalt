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
  class EnvelopeRef {
   public:
    EnvelopeRef(const std::string& shuffler_public_key_pem,
                EncryptedMessage::EncryptionScheme shuffler_scheme);

    virtual ~EnvelopeRef();

    virtual void MergeOutOf(EnvelopeRef* other) = 0;
    virtual const Envelope& ReadEnvelope() = 0;
    virtual size_t Size() = 0;

    // Populates |*encrypted_message| with the encryption of the current
    // value of the Envelope. Returns true for success or false for failure.
    bool MakeEncryptedEnvelope(EncryptedMessage* encrypted_message);

   private:
    EnvelopeRef() = delete;
    EnvelopeRef(const EnvelopeRef&) = delete;
    EnvelopeRef& operator=(const EnvelopeRef&) = delete;

    util::EncryptedMessageMaker encrypt_to_shuffler_;
  };

  ObservationStore(const std::string& analyzer_public_key_pem,
                   EncryptedMessage::EncryptionScheme analyzer_scheme);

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
  virtual std::unique_ptr<EnvelopeRef> GetEnvelope() = 0;

  // Returns an approximation to the size of the Envelope in bytes. This
  // value is the sum of the sizes of the serialized, encrypted Observations
  // contained in the Envelope. But the size of the EncryptedMessage
  // produced by the method MakeEncryptedEnvelope() may be somewhat larger
  // than this because the Envelope itself may be encrypted to the Shuffler.
  virtual size_t Size() const = 0;
  virtual bool Empty() const = 0;

 private:
  util::EncryptedMessageMaker encrypt_to_analyzer_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_H_
