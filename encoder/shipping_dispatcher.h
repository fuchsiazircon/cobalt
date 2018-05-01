// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_SHIPPING_DISPATCHER_H_
#define COBALT_ENCODER_SHIPPING_DISPATCHER_H_

#include <map>
#include <memory>

#include "./observation.pb.h"
#include "encoder/shipping_manager.h"
#include "third_party/clearcut/uploader.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace cobalt {
namespace encoder {

typedef ObservationMetadata::ShufflerBackend ShufflerBackend;
using tensorflow_statusor::StatusOr;

class ShippingDispatcher {
 public:
  void Register(ShufflerBackend backend,
                std::unique_ptr<ShippingManager> manager);

  void Start();
  void RequestSendSoon();
  void RequestSendSoon(ShippingManager::SendCallback send_callback);
  void WaitUntilIdle(std::chrono::seconds max_wait);
  ShippingManager::Status AddObservation(
      const Observation& observation,
      std::unique_ptr<ObservationMetadata> metadata);
  util::Status last_send_status(ShufflerBackend backend);
  StatusOr<std::unique_ptr<EnvelopeMaker>> TakeActiveEnvelopeMaker(
      ShufflerBackend backend);

  size_t NumSendAttempts();
  size_t NumFailedAttempts();

 private:
  StatusOr<ShippingManager*> manager(ShufflerBackend backend);

  std::map<ShufflerBackend, std::unique_ptr<ShippingManager>>
      shipping_managers_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_SHIPPING_DISPATCHER_H_
