// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <mutex>
#include <utility>

#include "./logging.h"
#include "encoder/shipping_manager.h"

namespace cobalt {
namespace encoder {

ShippingManager::ShippingManager(
    size_t max_bytes_per_observation, size_t max_bytes_per_envelope,
    size_t max_bytes_total, size_t min_envelope_send_size,
    std::chrono::seconds schedule_interval, std::chrono::seconds min_interval,
    std::chrono::seconds initial_rpc_deadline,
    std::chrono::seconds deadline_per_send_attempt,
    const std::string& analyzer_public_key_pem,
    EncryptedMessage::EncryptionScheme analyzer_scheme,
    const std::string& shuffler_public_key_pem,
    EncryptedMessage::EncryptionScheme shuffler_scheme,
    SendRetryerInterface* send_retryer)
    : max_bytes_per_observation_(max_bytes_per_observation),
      max_bytes_per_envelope_(max_bytes_per_envelope),
      max_bytes_total_(max_bytes_total),
      min_envelope_send_size_(min_envelope_send_size),
      envelope_send_threshold_size_(size_t(0.6 * max_bytes_per_envelope)),
      total_bytes_send_threshold_(size_t(0.6 * max_bytes_total)),
      schedule_interval_(schedule_interval),
      min_interval_(min_interval),
      initial_rpc_deadline_(initial_rpc_deadline),
      deadline_per_send_attempt_(deadline_per_send_attempt),
      analyzer_public_key_pem_(analyzer_public_key_pem),
      analyzer_scheme_(analyzer_scheme),
      shuffler_public_key_pem_(shuffler_public_key_pem),
      shuffler_scheme_(shuffler_scheme),
      send_retryer_(send_retryer),
      active_envelope_maker_(new EnvelopeMaker(
          analyzer_public_key_pem, analyzer_scheme, shuffler_public_key_pem,
          shuffler_scheme, max_bytes_per_observation, max_bytes_per_envelope)) {
  CHECK_LE(max_bytes_per_observation, max_bytes_per_envelope);
  CHECK_LE(max_bytes_per_envelope, max_bytes_total);
  CHECK_LE(min_envelope_send_size, max_bytes_per_envelope);
  CHECK_LE(min_interval.count(), schedule_interval.count());
  CHECK(send_retryer);
}

ShippingManager::~ShippingManager() {
  if (!worker_thread_.joinable()) {
    return;
  }
  ShutDown();
  VLOG(4) << "ShippingManager waiting for worker thread to exit...";
  worker_thread_.join();
}

void ShippingManager::Start() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    // We set idle_ and waiting_for_schedule_ to false since we are about to
    // start the worker thread. The worker thread will set these variables
    // to true at the appropriate times.
    idle_ = false;
    waiting_for_schedule_ = false;
  }
  std::thread t([this] { this->Run(); });
  worker_thread_ = std::move(t);
}

ShippingManager::Status ShippingManager::AddObservation(
    const Observation& observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (shut_down_) {
    return kShutDown;
  }
  if (temporarily_full_) {
    // Not just the current EnvelopeMaker, but the ShippingManager in
    // general is full. This should be very rare. Unless there is a problem
    // with sending Observations to the server we should never be full.
    // The dynamics of when this might happen will be different once we
    // implement local persistence of Observations.
    return kFull;
  }
  switch (active_envelope_maker_->AddObservation(observation,
                                                 std::move(metadata))) {
    case EnvelopeMaker::kOk:
      VLOG(4) << "ShippingManager::AddObservation: OK";
      // Set idle_ false because any thread that invokes WaitUntilIdle() after
      // this should wait until the Observatoin just added has been sent.
      idle_ = false;
      break;

    case EnvelopeMaker::kObservationTooBig:
      return kObservationTooBig;

    case EnvelopeMaker::kEnvelopeFull:
      // This should be very rare because of the fact that we invoke
      // RequestSendSoon() below when size() >= envelope_send_threshold_size_.
      // This should prevent us from getting to the point that the active
      // EnvelopeMaker is ever full.
      RequestSendSoonLockHeld();
      return kFull;

    case EnvelopeMaker::kEncryptionFailed:
      return kEncryptionFailed;
  }
  if (active_envelope_maker_->size() >= envelope_send_threshold_size_) {
    // The active EnvelopeMaker is starting to get too large. Initiate
    // a send.
    RequestSendSoonLockHeld();
  }

  size_t new_total_bytes =
      envelopes_to_send_total_bytes_ + active_envelope_maker_->size();

  if (new_total_bytes > total_bytes_send_threshold_) {
    RequestSendSoonLockHeld();
    if (new_total_bytes > max_bytes_total_) {
      // Not just the current EnvelopeMaker, but the ShippingManager in general
      // is now temporarily full. This should be very rare. Unless there is
      // a problem with sending Observations to the server we should never
      // be full.
      temporarily_full_ = true;
    }
  }

  add_observation_notifier_.notify_all();
  return kOk;
}

// The caller must hold a lock on mutex_.
void ShippingManager::RequestSendSoonLockHeld() {
  expedited_send_requested_ = true;
  expedited_send_notifier_.notify_all();
}

void ShippingManager::RequestSendSoon() {
  VLOG(4) << "ShippingManager: Expedited send requested.";
  std::lock_guard<std::mutex> lock(mutex_);
  RequestSendSoonLockHeld();
  // We set waiting_for_schedule_ false here so that if the calling thread
  // invokes WaitUntilWorkerWaiting() after this then it will be waiting
  // for a *subsequent* time that the worker thread enters the
  // waiting-for-schedule state.
  waiting_for_schedule_ = false;
}

bool ShippingManager::shut_down() {
  std::lock_guard<std::mutex> lock(mutex_);
  return shut_down_;
}

void ShippingManager::ShutDown() {
  std::lock_guard<std::mutex> lock(mutex_);
  cancel_handle_.TryCancel();
  shut_down_ = true;
  shutdown_notifier_.notify_all();
  add_observation_notifier_.notify_all();
  expedited_send_notifier_.notify_all();
  idle_notifier_.notify_all();
  waiting_for_schedule_notifier_.notify_all();
  VLOG(4) << "ShippingManager: shut-down requested.";
}

void ShippingManager::Run() {
  while (true) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (shut_down_) {
      return;
    }

    // We start each iteration of the loop with a sleep of min_interval_.
    // This ensures that we never send twice within one min_interval_ period.

    // Sleep for min_interval_ or until shut_down_.
    VLOG(4) << "ShippingManager worker: sleeping for " << min_interval_.count()
            << " seconds.";
    shutdown_notifier_.wait_for(lock, min_interval_,
                                [this] { return (this->shut_down_); });
    VLOG(4) << "ShippingManager worker: waking up from sleep. shut_down_="
            << shut_down_;
    if (shut_down_) {
      return;
    }

    if (active_envelope_maker_->Empty() &&
        envelopes_to_send_total_bytes_ == 0) {
      // There are no Observations at all in the ShippingManager. Wait
      // forever until notified that one arrived or shut down.
      VLOG(4) << "ShippingManager worker: waiting for an Observation to "
                 "arrive.";
      idle_ = true;
      idle_notifier_.notify_all();
      add_observation_notifier_.wait(lock, [this] {
        return (this->shut_down_ || !this->active_envelope_maker_->Empty());
      });
      idle_ = false;
    } else {
      auto now = std::chrono::system_clock::now();
      if (next_scheduled_send_time_ <= now || expedited_send_requested_) {
        VLOG(4) << "ShippingManager worker: time to send now.";
        PrepareForSendLockHeld();
        lock.unlock();
        SendAllEnvelopes();
        next_scheduled_send_time_ =
            std::chrono::system_clock::now() + schedule_interval_;
        lock.lock();
      } else {
        // Wait until the next scheduled send time or until notified of
        // a new request for an expedited send or we are shut down.
        VLOG(4) << "ShippingManager worker: waiting "
                << schedule_interval_.count()
                << " seconds for next scheduled send.";
        waiting_for_schedule_ = true;
        waiting_for_schedule_notifier_.notify_all();
        expedited_send_notifier_.wait_until(
            lock, next_scheduled_send_time_,
            [this] { return (this->shut_down_ || expedited_send_requested_); });
        waiting_for_schedule_ = false;
      }
    }
  }
}

// A lock on mutex_ should be held by the caller.
void ShippingManager::PrepareForSendLockHeld() {
  expedited_send_requested_ = false;
  std::unique_ptr<EnvelopeMaker> latest_envelope_maker(new EnvelopeMaker(
      analyzer_public_key_pem_, analyzer_scheme_, shuffler_public_key_pem_,
      shuffler_scheme_, max_bytes_per_observation_, max_bytes_per_envelope_));
  active_envelope_maker_.swap(latest_envelope_maker);
  envelopes_to_send_total_bytes_ += latest_envelope_maker->size();
  envelopes_to_send_.emplace_front(std::move(latest_envelope_maker));
}

void ShippingManager::SendAllEnvelopes() {
  std::deque<std::unique_ptr<EnvelopeMaker>> envelopes_that_failed;
  while (!envelopes_to_send_.empty()) {
    SendOneEnvelope(&envelopes_that_failed);
  }
  envelopes_to_send_ = std::move(envelopes_that_failed);
  size_t envelopes_to_send_total_bytes = 0;
  for (const auto& env : envelopes_to_send_) {
    envelopes_to_send_total_bytes += env->size();
  }
  VLOG(5) << "ShippingManager: envelopes_to_send_total_bytes="
          << envelopes_to_send_total_bytes;

  std::lock_guard<std::mutex> lock(mutex_);
  envelopes_to_send_total_bytes_ = envelopes_to_send_total_bytes;
  if (envelopes_to_send_total_bytes_ + active_envelope_maker_->size() <
      max_bytes_total_) {
    temporarily_full_ = false;
  }
}

void ShippingManager::SendOneEnvelope(
    std::deque<std::unique_ptr<EnvelopeMaker>>* envelopes_that_failed) {
  std::unique_ptr<EnvelopeMaker> envelope_to_send;
  size_t envelope_to_send_size = 0;
  while (!envelopes_to_send_.empty() &&
         envelope_to_send_size < min_envelope_send_size_ &&
         envelope_to_send_size + envelopes_to_send_.front()->size() <=
             max_bytes_per_envelope_) {
    std::unique_ptr<EnvelopeMaker> next = std::move(envelopes_to_send_.front());
    envelopes_to_send_.pop_front();
    if (!envelope_to_send) {
      envelope_to_send = std::move(next);
    } else {
      envelope_to_send->MergeOutOf(next.get());
    }
    envelope_to_send_size = envelope_to_send->size();
  }
  if (!envelope_to_send) {
    return;
  }
  EncryptedMessage encrypted_envelope;
  if (!envelope_to_send->MakeEncryptedEnvelope(&encrypted_envelope)) {
    // TODO(rudominer) log
    // Drop on floor.
    return;
  }

  VLOG(5) << "ShippingManager worker: Sending Envelope of size "
          << envelope_to_send->size() << " bytes.";
  auto status = send_retryer_->SendToShuffler(
      initial_rpc_deadline_, deadline_per_send_attempt_, &cancel_handle_,
      encrypted_envelope);
  if (status.ok()) {
    VLOG(4) << "ShippingManager::SendOneEnvelope: OK";
    return;
  }

  VLOG(4) << "ShippingManager::SendOneEnvelope failed: (" << status.error_code()
          << ") " << status.error_message();
  envelopes_that_failed->emplace_back(std::move(envelope_to_send));
}

void ShippingManager::WaitUntilIdle(std::chrono::seconds max_wait) {
  std::unique_lock<std::mutex> lock(mutex_);
  if (shut_down_ || idle_) {
    return;
  }
  idle_notifier_.wait_for(lock, max_wait,
                          [this] { return (shut_down_ || idle_); });
}

void ShippingManager::WaitUntilWorkerWaiting(std::chrono::seconds max_wait) {
  std::unique_lock<std::mutex> lock(mutex_);
  if (shut_down_ || waiting_for_schedule_) {
    return;
  }
  waiting_for_schedule_notifier_.wait_for(
      lock, max_wait, [this] { return (shut_down_ || waiting_for_schedule_); });
}

}  // namespace encoder
}  // namespace cobalt
