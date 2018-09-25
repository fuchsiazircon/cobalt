// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_UPLOAD_SCHEDULER_H_
#define COBALT_UTIL_UPLOAD_SCHEDULER_H_

#include <chrono>

#include "./logging.h"

namespace cobalt {
namespace util {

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
class UploadScheduler {
 public:
  // Use this constant instead of std::chrono::seconds::max() in
  // UploadScheduler below in order to effectively set the wait time to
  // infinity.
  static const std::chrono::seconds kMaxSeconds;

  template <class Interval, class MinInterval>
  UploadScheduler(Interval schedule_interval, MinInterval min_interval)
      : UploadScheduler(schedule_interval, min_interval, schedule_interval) {}

  template <class Interval, class MinInterval, class InitialInterval>
  UploadScheduler(Interval schedule_interval, MinInterval min_interval,
                  InitialInterval initial_interval)
      : current_interval_(
            std::chrono::duration_cast<std::chrono::seconds>(initial_interval)),
        target_interval_(std::chrono::duration_cast<std::chrono::seconds>(
            schedule_interval)),
        min_interval_(
            std::chrono::duration_cast<std::chrono::seconds>(min_interval)) {
    CHECK_GE(min_interval.count(), 0);
    CHECK_LE(current_interval_.count(), target_interval_.count());
    CHECK_LE(min_interval_.count(), target_interval_.count());
    CHECK_LE(schedule_interval.count(), kMaxSeconds.count());
  }

  std::chrono::seconds MinInterval() const { return min_interval_; };
  std::chrono::seconds Interval();

 private:
  std::chrono::seconds current_interval_;
  std::chrono::seconds target_interval_;
  std::chrono::seconds min_interval_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_UPLOAD_SCHEDULER_H_
