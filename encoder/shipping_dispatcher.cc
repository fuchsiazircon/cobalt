// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "encoder/shipping_dispatcher.h"

namespace cobalt {
namespace encoder {

namespace {

util::Status ConvertToStatus(const grpc::Status& status) {
  return util::Status((util::StatusCode)status.error_code(),
                      status.error_message(), status.error_details());
}

}  // namespace

ShippingDispatcher::ShippingDispatcher(
    const ShippingManagerParams& params,
    std::unique_ptr<clearcut::ClearcutUploader> clearcut)
    : shipping_managers_(
          {{ShufflerBackend::LEGACY,
            new LegacyShippingManager(
                params.size_params_, params.scheduling_params_,
                params.envelope_maker_params_, params.send_retryer_params_,
                params.send_retryer_)},
           {ShufflerBackend::CLEARCUT_V1,
            new ClearcutV1ShippingManager(
                params.size_params_, params.scheduling_params_,
                params.envelope_maker_params_, params.send_retryer_params_,
                params.send_retryer_, std::move(clearcut))}}) {}

void ShippingDispatcher::Start() {
  manager(ShufflerBackend::LEGACY)->Start();
  manager(ShufflerBackend::CLEARCUT_V1)->Start();
}

void ShippingDispatcher::RequestSendSoon(ShufflerBackend backend) {
  manager(backend)->RequestSendSoon();
}

void ShippingDispatcher::RequestSendSoon(
    ShufflerBackend backend, ShippingManager::SendCallback send_callback) {
  manager(backend)->RequestSendSoon(send_callback);
}

void ShippingDispatcher::WaitUntilIdle(ShufflerBackend backend,
                                       std::chrono::seconds max_wait) {
  manager(backend)->WaitUntilIdle(max_wait);
}

ShippingManager::Status ShippingDispatcher::AddObservation(
    const Observation& observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  ShippingManager::Status status;
  for (int i = 0; i < metadata->backend_size(); i++) {
    auto shipping_manager = manager(metadata->backend(i));
    if (!shipping_manager) {
      VLOG(4) << "Unable to send to unregistered backend: "
              << metadata->backend(i);
    }
    status = shipping_manager->AddObservation(
        observation, std::make_unique<ObservationMetadata>(*metadata));
    if (status != ShippingManager::Status::kOk) {
      return status;
    }
  }
  return ShippingManager::Status::kOk;
}

util::Status ShippingDispatcher::last_send_status(ShufflerBackend backend) {
  return ConvertToStatus(manager(backend)->last_send_status());
}

std::unique_ptr<EnvelopeMaker> ShippingDispatcher::TakeActiveEnvelopeMaker(
    ShufflerBackend backend) {
  return manager(backend)->TakeActiveEnvelopeMaker();
}

ShippingManager* ShippingDispatcher::manager(ShufflerBackend backend) {
  return shipping_managers_[backend];
}

}  // namespace encoder
}  // namespace cobalt
