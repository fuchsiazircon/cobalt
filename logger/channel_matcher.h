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

class ChannelMatcher {
 public:
  bool Matches(const MetricDefinition *metric, const std::string &channel);

 protected:
  statusor::StatusOr<bool> ReadCache(const MetricDefinition *metric);
  virtual void WriteCache(const MetricDefinition *metric, bool value);

 private:
  struct Data {
    std::string previous_channel;
    std::map<int, std::map<int, std::map<int, bool>>> matcher_cache;
  };

  util::ProtectedFields<Data> data_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_CHANNEL_MATCHER_H_
