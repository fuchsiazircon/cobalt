// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_STORE_DISPATCHER_H_
#define COBALT_ENCODER_OBSERVATION_STORE_DISPATCHER_H_

#include <map>
#include <memory>

#include "encoder/observation_store.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace encoder {

class ObservationStoreDispatcher {
 public:
  tensorflow_statusor::StatusOr<ObservationStore::StoreStatus>
  AddEncryptedObservation(std::unique_ptr<EncryptedMessage> message,
                          std::unique_ptr<ObservationMetadata> metadata);

  tensorflow_statusor::StatusOr<ObservationStore *> store(
      ObservationMetadata::ShufflerBackend backend);

  void Register(ObservationMetadata::ShufflerBackend backend,
                std::unique_ptr<ObservationStore> store);

 private:
  std::map<ObservationMetadata::ShufflerBackend,
           std::unique_ptr<ObservationStore>>
      observation_stores_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_STORE_DISPATCHER_H_
