// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "encoder/shipping_dispatcher.h"
#include "third_party/tensorflow_statusor/status_macros.h"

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

util::Status ShippingDispatcher::Start() {
  ShippingManager* m;
  CB_ASSIGN_OR_RETURN(m, manager(ShufflerBackend::LEGACY));
  m->Start();
  CB_ASSIGN_OR_RETURN(m, manager(ShufflerBackend::CLEARCUT_V1));
  m->Start();
  return util::Status::OK;
}

util::Status ShippingDispatcher::RequestSendSoon(ShufflerBackend backend) {
  if (backend == ShufflerBackend::ALL) {
    for (auto manager : shipping_managers_) {
      manager.second->RequestSendSoon();
    }
  } else {
    ShippingManager* m;
    CB_ASSIGN_OR_RETURN(m, manager(backend));
    m->RequestSendSoon();
  }
  return util::Status::OK;
}

util::Status ShippingDispatcher::RequestSendSoon(
    ShufflerBackend backend, ShippingManager::SendCallback send_callback) {
  if (backend == ShufflerBackend::ALL) {
    return util::Status(util::StatusCode::INVALID_ARGUMENT,
                        "RequestSendSoon cannot accept a send callback with "
                        "ShufflerBackend::ALL");
  }
  ShippingManager* m;
  CB_ASSIGN_OR_RETURN(m, manager(backend));
  m->RequestSendSoon(send_callback);
  return util::Status::OK;
}

util::Status ShippingDispatcher::WaitUntilIdle(ShufflerBackend backend,
                                               std::chrono::seconds max_wait) {
  if (backend == ShufflerBackend::ALL) {
    for (auto manager : shipping_managers_) {
      manager.second->WaitUntilIdle(max_wait);
    }
  } else {
    ShippingManager* m;
    CB_ASSIGN_OR_RETURN(m, manager(backend));
    m->WaitUntilIdle(max_wait);
  }
  return util::Status::OK;
}

ShippingManager::Status ShippingDispatcher::AddObservation(
    const Observation& observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  ShippingManager::Status status;
  for (int i = 0; i < metadata->backend_size(); i++) {
    auto shipping_manager_or = manager(metadata->backend(i));
    if (!shipping_manager_or.ok()) {
      VLOG(4) << "Unable to send to unregistered backend: "
              << metadata->backend(i);
      continue;
    }
    ShippingManager* shipping_manager = shipping_manager_or.ConsumeValueOrDie();
    status = shipping_manager->AddObservation(
        observation, std::make_unique<ObservationMetadata>(*metadata));
    if (status != ShippingManager::Status::kOk) {
      return status;
    }
  }
  return ShippingManager::Status::kOk;
}

util::Status ShippingDispatcher::last_send_status(ShufflerBackend backend) {
  ShippingManager* m;
  CB_ASSIGN_OR_RETURN(m, manager(backend));
  return ConvertToStatus(m->last_send_status());
}

StatusOr<std::unique_ptr<EnvelopeMaker>>
ShippingDispatcher::TakeActiveEnvelopeMaker(ShufflerBackend backend) {
  ShippingManager* m;
  CB_ASSIGN_OR_RETURN(m, manager(backend));
  return m->TakeActiveEnvelopeMaker();
}

StatusOr<ShippingManager*> ShippingDispatcher::manager(
    ShufflerBackend backend) {
  if (shipping_managers_.find(backend) == shipping_managers_.end()) {
    return util::Status(util::StatusCode::NOT_FOUND,
                        "Could not find requested shipping manager");
  } else {
    return shipping_managers_[backend];
  }
}

}  // namespace encoder
}  // namespace cobalt
