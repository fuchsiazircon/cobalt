// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_STATUS_H_
#define COBALT_LOGGER_STATUS_H_

namespace cobalt {
namespace logger {

enum Status {
  kOK = 0,
  kInvalidArguments = 1,
  kInvalidConfig = 2,
  kTooBig = 3,
  kFull = 4,
  kOther = 5
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_STATUS_H_
