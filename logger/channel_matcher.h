// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_CHANNEL_MATCHER_H_
#define COBALT_LOGGER_CHANNEL_MATCHER_H_

#include <string>

#include "config/metric_definition.pb.h"

namespace cobalt {
namespace logger {

class ChannelMatcher {
 public:
  bool Matches(const MetricDefinition *metric, const std::string &channel);

 private:
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_CHANNEL_MATCHER_H_
