// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/observation_writer.h"

#include <memory>
#include <utility>

#include "src/logging.h"
#include "src/pb/observation.pb.h"
#include "src/tracing.h"
#include "src/uploader/shipping_manager.h"

namespace cobalt::logger {

void ObservationWriter::AddRandomId(Observation* observation) const {
  static const size_t kNumRandomBytes = 8;
  observation->set_allocated_random_id(new std::string(kNumRandomBytes, 0));
  random_.RandomString(observation->mutable_random_id());
}

Status ObservationWriter::WriteObservation(const std::unique_ptr<Observation>& observation,
                                           std::unique_ptr<ObservationMetadata> metadata,
                                           bool is_contribution) const {
  TRACE_DURATION("cobalt_core", "ObservationWriter::WriteObservation");

  AddRandomId(observation.get());

  Envelope envelope;
  ObservationBatch* batch = envelope.add_batch();
  *batch->mutable_meta_data() = *metadata;
  if (observation_encrypter_) {
    auto encrypted_observation = batch->add_encrypted_observation();
    if (!observation_encrypter_->Encrypt(*observation, encrypted_observation)) {
      Status result(StatusCode::INTERNAL, "Encryption of an Observation failed.");
      LOG(ERROR) << result;
      return result;
    }
  }
  Status store_status = shipping_manager_->SendEnvelopeToBackend(envelope);
  if (!store_status.ok()) {
    LOG_FIRST_N(ERROR, 10) << "ObservationStore::StoreObservation() failed with status: "
                           << store_status;
    return store_status;
  }
  return Status::OkStatus();
}

}  // namespace cobalt::logger
