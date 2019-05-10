// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_mapper.h"

#include <utility>

#include "./logging.h"

namespace cobalt {
namespace logger {

ChannelMapper::ChannelMapper(
    std::map<ReleaseStage, std::vector<std::string>> channel_map)
    : channel_map_(std::move(channel_map)) {}

ChannelMapper::ChannelMapper(std::vector<std::string> debug_channels)
    : ChannelMapper({{ReleaseStage::DEBUG, std::move(debug_channels)}}) {}

ReleaseStage ChannelMapper::ToReleaseStage(const std::string &channel) {
  if (data_.const_lock()->previous_channel == channel) {
    return data_.const_lock()->previous_stage;
  }
  auto locked = data_.lock();
  locked->previous_channel = channel;
  locked->previous_stage = ReleaseStage::GA;
  for (const auto &entry : channel_map_) {
    for (const auto &debug_channel : entry.second) {
      if (channel == debug_channel) {
        locked->previous_stage = entry.first;
      }
    }
  }
  return locked->previous_stage;
}

}  // namespace logger
}  // namespace cobalt
