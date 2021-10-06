// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/status.h"

namespace cobalt::util {

const Status &Status::OK = Status();
const Status &Status::CANCELLED = Status(StatusCode::CANCELLED, "");

std::ostream &operator<<(std::ostream &os, const Status &x) {
  os << x.ToString();
  return os;
}
}  // namespace cobalt::util
