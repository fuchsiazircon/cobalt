// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CLIENT_TIMER_TIMER_H
#define CLIENT_TIMER_TIMER_H

#include <stdlib.h>

#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <queue>
#include <unordered_map>

namespace cobalt {
namespace client {

// Used to store all necessary values for a Timer to be able to create an 
// Observation. 
template<class ObservationPartClass>
struct TimerVal {
  uint32_t metric_id = -1;
  uint32_t encoding_id = -1;
  uint64_t timestamp_start = -1;
  uint64_t timestamp_end = -1;
  std::chrono::seconds ttl;
  // Holds the name of the part which the timer should hold in case of a
  // mutipart Observation.
  std::string part_name;
  // Used for the extra fields of a multipart Observation.
  std::vector<ObservationPartClass> observation;
};

// Checks that the arguments could be valid metric arguments.
bool isValidMetricArguments(uint32_t metric_id, uint32_t encoding_id);

// Checks that the arguments could be valid timer arguments.
bool isValidTimerArguments(const std::string& timer_id, uint32_t timeout_s);

// The ObservationPartClass is the type the client uses to store the non timer
// observation fields.
template<class ObservationPartClass>
class Timer {
 private:
  // Map from a timer's ttl to its timer_id.
  std::map<std::chrono::seconds, std::string> timer_ttl_;
  // Map from timer_id to the TimerVal values associated with it.
  std::unordered_map<std::string, TimerVal<ObservationPartClass>> timer_values_;
  // Lock which ensures the maps' integrity in a multithreaded environment.
  std::mutex mutex_lock_;
};

}  // namespace client
}  // namespace cobalt

#endif  // CLIENT_TIMER_TIMER_H
