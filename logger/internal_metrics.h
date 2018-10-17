// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_INTERNAL_LOGGER_H_
#define COBALT_LOGGER_INTERNAL_LOGGER_H_

#include <memory>
#include <string>

#include "logger/logger_interface.h"

namespace cobalt {
namespace logger {

class InternalMetrics {};

class ConcreteInternalMetrics : public InternalMetrics {
 public:
  explicit ConcreteInternalMetrics(std::unique_ptr<LoggerInterface> logger);

 private:
  std::unique_ptr<LoggerInterface> logger_;
};

class NoOpInternalMetrics : public InternalMetrics {};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_INTERNAL_LOGGER_H_
