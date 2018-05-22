// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_UPLOADER_H_
#define COBALT_ENCODER_OBSERVATION_UPLOADER_H_

#include <string>

#include "./encrypted_message.pb.h"
#include "encoder/observation_store.h"
#include "util/encrypted_message_util.h"
#include "util/protected_fields.h"

namespace cobalt {
namespace encoder {

class ObservationUploader {
 public:
  // Use this constant instead of std::chrono::seconds::max() in
  // ScheduleParams below in order to effectively set the wait time to
  // infinity.
  static const std::chrono::seconds kMaxSeconds;

  // Parameters passed to the ShippingManager constructor that control its
  // behavior with respect to scheduling.
  //
  // schedule_interval: How frequently should ShippingManager perform regular
  // periodic sends to the Shuffler? Set to kMaxSeconds to effectively
  // disable periodic sends.
  //
  // min_interval: Because of expedited sends, ShippingManager may sometimes
  // send to the Shuffler more frequently than |schedule_interval|. This
  // parameter is a safety setting. ShippingManager will never perform two
  // sends within a single period of |min_interval| seconds.
  //
  // REQUIRED:
  // 0 <= min_interval <= schedule_interval <= kMaxSeconds
  class ScheduleParams {
   public:
    ScheduleParams(std::chrono::seconds schedule_interval,
                   std::chrono::seconds min_interval)
        : schedule_interval_(schedule_interval), min_interval_(min_interval) {
      CHECK_GE(min_interval.count(), 0);
      CHECK_LE(min_interval_.count(), schedule_interval_.count());
      CHECK_LE(schedule_interval.count(), kMaxSeconds.count());
    }

   private:
    friend class ObservationUploader;
    std::chrono::seconds schedule_interval_;
    std::chrono::seconds min_interval_;
  };

  ObservationUploader(ObservationStore* observation_store,
                      const ScheduleParams& schedule_params);

  virtual ~ObservationUploader();

  enum AddStatus {
    // AddObservation() succeeded.
    kOk = 0,

    // The Observation was not added to the Envelope because it is
    // too big.
    kObservationTooBig,

    // The Observation was not added to the Envelope because the
    // envelope is full. The Observation itself is not too big
    // to be added otherwise.
    kStoreFull,

    // The Observation was not added to the Envelope because the encryption
    // failed.
    kEncryptionFailed,
  };

  void StartWorkerThread();
  using SendCallback = std::function<void(bool)>;
  void RequestSendSoon(SendCallback send_callback = SendCallback());
  void WaitUntilIdle(std::chrono::seconds max_wait);

 private:
  virtual void DoWork();
  virtual void ShutDown();

  ObservationStore* observation_store_;
  const ScheduleParams schedule_params_;

  std::thread worker_thread_;
  // Variables accessed only by the worker thread. These are not
  // protected by a mutex.
  std::chrono::system_clock::time_point next_scheduled_send_time_;

  struct ProtectedState {
    bool shut_down;
    bool expedited_send_requested;
    bool waiting_for_schedule;
    bool idle;

    std::condition_variable shutdown_notifier;
    std::condition_variable waiting_for_schedule_notifier;
    std::condition_variable expedited_send_notifier;
    std::condition_variable idle_notifier;
    std::condition_variable add_observation_notifier;
  };
  util::ProtectedFields<ProtectedState>::LockedFields lock_state() {
    return protected_state_.Lock();
  }
  util::ProtectedFields<ProtectedState> protected_state_;

  void PrepareForSendWithLockedState(ProtectedState* state);
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_UPLOADER_H_
