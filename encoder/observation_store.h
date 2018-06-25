// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_STORE_H_
#define COBALT_ENCODER_OBSERVATION_STORE_H_

#include <deque>
#include <memory>
#include <vector>

#include "./observation.pb.h"
#include "encoder/encryption_manager.h"

namespace cobalt {
namespace encoder {

// ObservationStore is an abstract class that lets the encoder use different
// storage backends.
class ObservationStore {
 public:
  // EnvelopeContainer is a reference to whatever storage mechanism the
  // ObservationStore uses. It has support for merging two EnvelopeContainers
  // together. When an EnvelopeContainer is destroyed, the underlying data
  // should also be destroyed.
  class EnvelopeContainer {
   public:
    EnvelopeContainer(){};

    // Destroy the underlying data referred to by this envelope.
    virtual ~EnvelopeContainer(){};

    // Move all of the observations out of |other|. After this call |other| does
    // not refer to any data, and thus can be safely destroyed.
    virtual void MergeOutOf(EnvelopeContainer* other) = 0;

    // Returns a const reference to the Envelope. This is not necessarily a
    // cheap operation and may involve reading from disk.
    virtual const Envelope& ReadEnvelope() = 0;

    // Returns an estimated size on the wire of the resulting Envelope.
    virtual size_t Size() = 0;

   private:
    EnvelopeContainer(const EnvelopeContainer&) = delete;
    EnvelopeContainer& operator=(const EnvelopeContainer&) = delete;
  };

  // max_bytes_per_observation. StoreMessageAndMetadata() will return
  // kObservationTooBig if the given Observation's serialized size is bigger
  // than this.
  //
  // max_bytes_per_envelope. When returning an Envelope from GetEnvelope(),
  // ObservationStore will not return envelopes larger than this size. This
  // should be used to avoid sending messages over gRPC or HTTP don't get too
  // large.
  //
  // max_bytes_total. This is the maximum size of the Observations in the store.
  // If the size of the accumulated unsent Observation data reaches this value
  // then ObservationStore will not accept any more Observations:
  // StoreMessageAndMetadata() will return kStoreFull, until enough observations
  // are removed from the store.
  //
  // min_bytes_per_envelope: ObservationStore will attempt to combine Envelopes
  // with sizes smaller than this value (in bytes) into Envelopes whose size
  // exceeds this value prior to sending to the Shuffler.
  //
  // REQUIRED:
  // 0 <= max_bytes_per_observation <= max_bytes_per_envelope <= max_bytes_total
  // 0 <= min_bytes_per_envelope <= max_bytes_per_envelope
  explicit ObservationStore(size_t max_bytes_per_observation,
                            size_t max_bytes_per_envelope,
                            size_t max_bytes_total,
                            size_t min_bytes_per_envelope);

  virtual ~ObservationStore() {}

  enum StoreStatus {
    // StoreMessageAndMetadata() succeeded.
    kOk = 0,
    // The Observation was not added to the Envelope because it is too big.
    kObservationTooBig,
    // The observation was not added to the store because the it is full. The
    // Observation itself is not too big to be added otherwise.
    kStoreFull,
    // The Observation was not added to the store because of a file system
    // error.
    kWriteFailed,
  };

  StoreStatus AddMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata);

  // Returns an EnvelopeContainer of an envelope from the store.
  virtual std::unique_ptr<EnvelopeContainer> GetEnvelopeContainer() = 0;

  virtual void ReturnEnvelopes(
      std::deque<std::unique_ptr<EnvelopeContainer>> envelopes_to_return) = 0;

  // Returns an approximation to the size of the Envelope in bytes. This
  // value is the sum of the sizes of the serialized, encrypted Observations
  // contained in the Envelope. But the size of the EncryptedMessage
  // produced by the method MakeEncryptedEnvelope() may be somewhat larger
  // than this because the Envelope itself may be encrypted to the Shuffler.
  virtual size_t Size() const = 0;
  virtual size_t NextEnvelopeContainerSize() const = 0;

  // Returns wether or not the store is entirely empty.
  virtual bool Empty() const = 0;

  typedef std::function<void()> OnObservationsAddedCallback;
  void OnObservationsAdded(OnObservationsAddedCallback cb) {
    on_observations_added_callback_ = cb;
  }

  size_t max_bytes_per_observation() { return max_bytes_per_observation_; }
  size_t max_bytes_per_envelope() { return max_bytes_per_envelope_; }
  size_t max_bytes_total() { return max_bytes_total_; }
  size_t min_bytes_per_envelope() { return min_bytes_per_envelope_; }

 private:
  // Store an EncryptedMessage and ObservationMetadata in the store. In the
  // resulting Envelope, the EncryptedMessages should be grouped by
  // ObservationMetadata.
  virtual StoreStatus StoreMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) = 0;

  std::mutex mutex_;
  OnObservationsAddedCallback on_observations_added_callback_;

  size_t max_bytes_per_observation_;
  size_t max_bytes_per_envelope_;
  size_t max_bytes_total_;
  size_t min_bytes_per_envelope_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_H_
