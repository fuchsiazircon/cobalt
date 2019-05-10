// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_CHANNEL_MATCHER_H_
#define COBALT_LOGGER_CHANNEL_MATCHER_H_

#include <map>
#include <string>

#include "config/metric_definition.pb.h"
#include "third_party/statusor/statusor.h"
#include "util/protected_fields.h"

namespace cobalt {
namespace logger {

class ChannelMapper {
 public:
  ChannelMapper(std::vector<std::string> debug_channels);

  ReleaseStage MapToReleaseStage(const std::string &channel);

 private:
  struct Data {
    std::string previous_channel;
    ReleaseStage previous_stage;
  };

  util::ProtectedFields<Data> data_;
  const std::vector<std::string> debug_channels_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_CHANNEL_MATCHER_H_
