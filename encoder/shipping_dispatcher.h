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
  class ShippingManagerParams {
   public:
    ShippingManagerParams(
        ShippingManager::SizeParams size_params,
        ShippingManager::ScheduleParams scheduling_params,
        ShippingManager::EnvelopeMakerParams envelope_maker_params,
        ShippingManager::SendRetryerParams send_retryer_params,
        SendRetryerInterface* send_retryer)
        : size_params_(size_params),
          scheduling_params_(scheduling_params),
          envelope_maker_params_(envelope_maker_params),
          send_retryer_params_(send_retryer_params),
          send_retryer_(send_retryer) {}

   private:
    friend class ShippingDispatcher;

    ShippingManager::SizeParams size_params_;
    ShippingManager::ScheduleParams scheduling_params_;
    ShippingManager::EnvelopeMakerParams envelope_maker_params_;
    ShippingManager::SendRetryerParams send_retryer_params_;
    SendRetryerInterface* send_retryer_;
  };

  ShippingDispatcher(const ShippingManagerParams& shippnig_manager_params,
                     std::unique_ptr<clearcut::ClearcutUploader> clearcut);

  util::Status Start();
  util::Status RequestSendSoon(ShufflerBackend backend);
  util::Status RequestSendSoon(ShufflerBackend backend,
                               ShippingManager::SendCallback send_callback);
  util::Status WaitUntilIdle(ShufflerBackend backend,
                             std::chrono::seconds max_wait);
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

  ShippingManager::Status AddObservationFor(
      const Observation& observation,
      std::unique_ptr<ObservationMetadata> metadata, ShufflerBackend backend);

  std::map<ShufflerBackend, ShippingManager*> shipping_managers_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_SHIPPING_DISPATCHER_H_
