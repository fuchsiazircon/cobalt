// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <thread>

#include "./logging.h"
#include "encoder/observation_uploader.h"

namespace cobalt {
namespace encoder {

namespace {
std::string ToString(const std::chrono::system_clock::time_point& t) {
  std::time_t time_struct = std::chrono::system_clock::to_time_t(t);
  return std::ctime(&time_struct);
}
}  // namespace

// Definition of the static constant declared in shipping_manager.h.
// This must be less than 2^31. There appears to be a bug in
// std::condition_variable::wait_for() in which setting the wait time to
// std::chrono::seconds::max() effectively sets the wait time to zero.
const std::chrono::seconds ObservationUploader::kMaxSeconds(999999999);

ObservationUploader::ObservationUploader(ObservationStore* observation_store,
                                         const ScheduleParams& schedule_params)
    : observation_store_(observation_store),
      schedule_params_(schedule_params) {}

ObservationUploader::~ObservationUploader() {
  if (!worker_thread_.joinable()) {
    return;
  }
  ShutDown();
  VLOG(4) << "ObservationUploader waiting for worker thread to exit...";
  worker_thread_.join();
}

void ObservationUploader::StartWorkerThread() {
  std::thread t([this] { this->DoWork(); });
  worker_thread_ = std::move(t);
}

void ObservationUploader::DoWork() {
  while (true) {
    auto state = lock_state();
    if (state->shut_down) {
      return;
    }

    // We start each iteration of the loop with a sleep of
    // schedule_params_.min_interval.
    // This ensures that we never send twice within one
    // schedule_params_.min_interval period.

    // Sleep for schedule_params_.min_interval or until shut_down_.
    VLOG(4) << "ShippingManager worker: sleeping for "
            << schedule_params_.min_interval_.count() << " seconds.";
    state->shutdown_notifier.wait_for(state.lock,
                                      schedule_params_.min_interval_,
                                      [&state] { return (state->shut_down); });
    VLOG(4) << "ShippingManager worker: waking up from sleep. shut_down_="
            << state->shut_down;
    if (state->shut_down) {
      return;
    }

    if (observation_store_->Empty() && observation_store_->Size() == 0) {
      // There are no Observations at all in the ShippingManager. Wait
      // forever until notified that one arrived or shut down.
      VLOG(4) << "ShippingManager worker: waiting for an Observation to "
                 "arrive.";
      state->idle = true;
      state->idle_notifier.notify_all();
      state->add_observation_notifier.wait(state.lock, [this, &state] {
        return (state->shut_down || !observation_store_->Empty());
      });
      state->idle = false;
    } else {
      auto now = std::chrono::system_clock::now();
      VLOG(4) << "now: " << ToString(now) << " next_scheduled_send_time_: "
              << ToString(next_scheduled_send_time_);
      if (next_scheduled_send_time_ <= now || state->expedited_send_requested) {
        VLOG(4) << "ShippingManager worker: time to send now.";
        PrepareForSendWithLockedState(state.get());
        state.lock.unlock();
        // SendAllEnvelopes();
        next_scheduled_send_time_ = std::chrono::system_clock::now() +
                                    schedule_params_.schedule_interval_;
        state.lock.lock();
      } else {
        // Wait until the next scheduled send time or until notified of
        // a new request for an expedited send or we are shut down.
        VLOG(4) << "ShippingManager worker: waiting "
                << schedule_params_.schedule_interval_.count()
                << " seconds for next scheduled send.";
        state->waiting_for_schedule = true;
        state->waiting_for_schedule_notifier.notify_all();
        state->expedited_send_notifier.wait_until(
            state.lock, next_scheduled_send_time_, [&state] {
              return (state->shut_down || state->expedited_send_requested);
            });
        state->waiting_for_schedule = false;
      }
    }
  }
}

void ObservationUploader::ShutDown() {}

void ObservationUploader::RequestSendSoon(SendCallback send_callback) {}

void ObservationUploader::WaitUntilIdle(std::chrono::seconds max_wait) {}

void ObservationUploader::PrepareForSendWithLockedState(ProtectedState* state) {
  state->expedited_send_requested = false;
}

}  // namespace encoder
}  // namespace cobalt
