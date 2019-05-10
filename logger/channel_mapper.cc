// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/channel_mapper.h"

#include "./logging.h"

namespace cobalt {
namespace logger {

ChannelMapper::ChannelMapper(std::vector<std::string> debug_channels)
    : debug_channels_(std::move(debug_channels)) {}

ReleaseStage ChannelMapper::MapToReleaseStage(const std::string &channel) {
  if (data_.const_lock()->previous_channel == channel) {
    return data_.const_lock()->previous_stage;
  }
  auto locked = data_.lock();
  locked->previous_channel = channel;
  locked->previous_stage = ReleaseStage::GA;
  for (auto debug_channel : debug_channels_) {
    if (channel == debug_channel) {
      locked->previous_stage = ReleaseStage::DEBUG;
    }
  }
  return locked->previous_stage;
}

}  // namespace logger
}  // namespace cobalt
