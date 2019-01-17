// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_STORE_UPDATE_RECIPIENT_H_
#define COBALT_ENCODER_OBSERVATION_STORE_UPDATE_RECIPIENT_H_

namespace cobalt {
namespace encoder {

// An ObservationStoreUpdateRecipient is any component that wishes to receive
// notifications when an Observation has been added to the ObservationStore.
class ObservationStoreUpdateRecipient {
 public:
  virtual ~ObservationStoreUpdateRecipient() = default;

  // Notifies the Recipient that AddEncryptedObservation() has been invoked on
  // the ObservationStore.
  // TODO(pesk): is this called exactly once per observation, or should it take
  // an argument giving the number of observations being added?
  virtual void NotifyObservationsAdded() = 0;

  // Returns the number of Observations that have been added to the
  // ObservationStore.
  virtual size_t num_observations_added() = 0;

  // Resets the count of Observations that have been added to the Observation
  // store.
  virtual void ResetObservationCounter() = 0;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_UPDATE_RECIPIENT_H_
