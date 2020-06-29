// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PUBLIC_ACTIVITY_LISTENER_INTERFACE_H_
#define COBALT_SRC_PUBLIC_ACTIVITY_LISTENER_INTERFACE_H_

#include <functional>

namespace cobalt {

enum ActivityState { ACTIVE, IDLE, UNKNOWN };

class ActivityListenerInterface {
 public:
  virtual void BeginWatching(const std::function<void(ActivityState)>& callback) = 0;

  virtual ActivityState state() = 0;
};

}  // namespace cobalt

#endif
