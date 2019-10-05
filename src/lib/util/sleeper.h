// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_SLEEPER_H_
#define COBALT_SRC_LIB_UTIL_SLEEPER_H_

#include <chrono>
#include <string>
#include <thread>

namespace cobalt {
namespace util {

// Allows us to mock out sleeping for tests.
class SleeperInterface {
 public:
  virtual ~SleeperInterface() = default;

  virtual void sleep_for(const std::chrono::milliseconds& sleep_duration) = 0;
};

class Sleeper : public SleeperInterface {
 public:
  Sleeper() = default;

  void sleep_for(const std::chrono::milliseconds& sleep_duration) override {
    std::this_thread::sleep_for(sleep_duration);
  }
};

class FakeSleeper : public SleeperInterface {
 public:
  FakeSleeper() = default;

  void sleep_for(const std::chrono::milliseconds& sleep_duration) override {
    sleep_duration_ = sleep_duration;
  }

  std::chrono::milliseconds sleep_duration() { return sleep_duration_; }

 private:
  std::chrono::milliseconds sleep_duration_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_SRC_LIB_UTIL_SLEEPER_H_
