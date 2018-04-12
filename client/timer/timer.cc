// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/timer/timer.h"

namespace cobalt {
namespace client {

bool isValid(const std::string& timer_id, uint32_t timeout_s){
    return  timer_id != "" && timeout_s > 0 && timeout_s < 300;
}
}  // namespace client
}  // namespace cobalt
