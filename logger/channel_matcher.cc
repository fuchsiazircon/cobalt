// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_matcher.h"

#include "re2/re2.h"

namespace cobalt {
namespace logger {

bool ChannelMatcher::Matches(const MetricDefinition *metric,
                             const std::string &channel) {
  if (metric->meta_data().acceptable_channels_size() == 0) {
    return true;
  }

  for (const auto &matcher : metric->meta_data().acceptable_channels()) {
    if (RE2::FullMatch(channel, matcher)) {
      return true;
    }
  }

  return false;
}

}  // namespace logger
}  // namespace cobalt
