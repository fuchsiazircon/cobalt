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
          {{ObservationMetadata::LEGACY,
            new LegacyShippingManager(
                params.size_params_, params.scheduling_params_,
                params.envelope_maker_params_, params.send_retryer_params_,
                params.send_retryer_)},
           {ObservationMetadata::CLEARCUT_V1,
            new ClearcutV1ShippingManager(
                params.size_params_, params.scheduling_params_,
                params.envelope_maker_params_, params.send_retryer_params_,
                params.send_retryer_, std::move(clearcut))}}) {}

util::Status ShippingDispatcher::Start() {
  ShippingManager* m;
  CB_ASSIGN_OR_RETURN(m, manager(ObservationMetadata::LEGACY));
  m->Start();
  CB_ASSIGN_OR_RETURN(m, manager(ObservationMetadata::CLEARCUT_V1));
  m->Start();
  return util::Status::OK;
}

util::Status ShippingDispatcher::RequestSendSoon(ShufflerBackend backend) {
  if (backend == ObservationMetadata::ALL) {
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
  if (backend == ObservationMetadata::ALL) {
    const size_t needed_callbacks = shipping_managers_.size();
    size_t seen_callbacks = 0;
    bool total_success = true;
    std::mutex seen_callbacks_mutex;
    auto lambda = [needed_callbacks, &seen_callbacks, &total_success,
                   &send_callback,
                   m = std::make_shared<std::mutex>()](bool success) {
      std::lock_guard<std::mutex> lock(*m);
      seen_callbacks += 1;
      total_success &= success;
      if (seen_callbacks == needed_callbacks) {
        send_callback(total_success);
      }
    };
    for (auto manager : shipping_managers_) {
      manager.second->RequestSendSoon(lambda);
    }
  } else {
    ShippingManager* m;
    CB_ASSIGN_OR_RETURN(m, manager(backend));
    m->RequestSendSoon(send_callback);
  }
  return util::Status::OK;
}

util::Status ShippingDispatcher::WaitUntilIdle(ShufflerBackend backend,
                                               std::chrono::seconds max_wait) {
  if (backend == ObservationMetadata::ALL) {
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

size_t ShippingDispatcher::NumSendAttempts() {
  size_t result = 0;
  for (auto manager : shipping_managers_) {
    result += manager.second->num_send_attempts();
  }
  return result;
}

size_t ShippingDispatcher::NumFailedAttempts() {
  size_t result = 0;
  for (auto manager : shipping_managers_) {
    result += manager.second->num_failed_attempts();
  }
  return result;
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
