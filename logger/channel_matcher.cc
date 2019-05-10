// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_matcher.h"

#include "./logging.h"

namespace cobalt {
namespace logger {

namespace {

bool endswith(const std::string &str, const std::string_view &suffix) {
  return str.size() >= suffix.size() &&
         str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool MatchesMatcher(const std::string &channel, const std::string &matcher) {
  bool suffix = matcher.find("*") == 0;
  bool prefix = endswith(matcher, "*");
  if (suffix && prefix) {
    if (channel.find(std::string_view(
            matcher.data() + 1, matcher.size() - 2)) != std::string::npos) {
      return true;
    }
  } else if (suffix) {
    if (endswith(channel,
                 std::string_view(matcher.data() + 1, matcher.size() - 1))) {
      return true;
    }
  } else if (prefix) {
    if (channel.find(std::string_view(matcher.data(), matcher.size() - 1)) ==
        0) {
      return true;
    }
  } else {
    if (channel == matcher) {
      return true;
    }
  }
  return false;
}

}  // namespace

bool ChannelMatcher::Matches(const MetricDefinition *metric,
                             const std::string &channel) {
  if (metric->meta_data().acceptable_channels_size() == 0) {
    return true;
  }

  {
    auto locked = data_.lock();

    if (channel != locked->previous_channel) {
      locked->matcher_cache.clear();
      locked->previous_channel = channel;
    }
  }

  auto result = ReadCache(metric);
  if (!result.ok()) {
    for (const auto &matcher : metric->meta_data().acceptable_channels()) {
      if (MatchesMatcher(channel, matcher)) {
        WriteCache(metric, true);
        return true;
      }
    }
    WriteCache(metric, false);
    return false;
  } else {
    return result.ConsumeValueOrDie();
  }
}

statusor::StatusOr<bool> ChannelMatcher::ReadCache(
    const MetricDefinition *metric) {
  uint32_t cid = metric->customer_id();
  uint32_t pid = metric->project_id();
  uint32_t mid = metric->id();

  try {
    return data_.const_lock()->matcher_cache.at(cid).at(pid).at(mid);
  } catch (std::out_of_range oor) {
    return util::Status::CANCELLED;
  }
}

void ChannelMatcher::WriteCache(const MetricDefinition *metric, bool value) {
  uint32_t cid = metric->customer_id();
  uint32_t pid = metric->project_id();
  uint32_t mid = metric->id();
  data_.lock()->matcher_cache[cid][pid][mid] = value;
}

}  // namespace logger
}  // namespace cobalt
