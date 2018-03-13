// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_BUCKETS_TRACKING_H_
#define COBALT_CONFIG_BUCKETS_TRACKING_H_

#include <memory>
#include <vector>

#include "config/buckets_config.h"

namespace cobalt {
namespace config {

typedef std::function<void(void)> CallFailed;
typedef std::function<void(std::vector<uint32_t>*, CallFailed)> BucketsSender;

class IntegerBuckets {
 public:
  IntegerBuckets(std::unique_ptr<IntegerBucketConfig> buckets_config,
                 BucketsSender buckets_sender);

  void AddInteger(int64_t val);

  void Send();

 private:
  const std::unique_ptr<IntegerBucketConfig> buckets_config_;
  std::vector<uint32_t> buckets_;
  BucketsSender buckets_sender_;
};

}  // namespace config
}  // namespace cobalt
#endif  // COBALT_CONFIG_BUCKETS_TRACKING_H_
