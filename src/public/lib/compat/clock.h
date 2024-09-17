// Copyright 2024 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PUBLIC_LIB_COMPAT_CLOCK_H_
#define COBALT_SRC_PUBLIC_LIB_COMPAT_CLOCK_H_

#include <chrono>

namespace cobalt::util::compat {

class boot_clock {
 public:
  using duration = std::chrono::nanoseconds;
  using time_point = std::chrono::time_point<boot_clock, duration>;
};

}  // namespace cobalt::util::compat

#endif  // THIRD_PARTY_COBALT_SRC_PUBLIC_LIB_COMPAT_CLOCK_H_
