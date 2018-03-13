// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/buckets.h"

#include <memory>
#include <vector>

#include "config/buckets_config.h"

namespace cobalt {
namespace config {
IntegerBuckets::IntegerBuckets(
    std::unique_ptr<IntegerBucketConfig> buckets_config,
    BucketsSender buckets_sender)
    : buckets_config_(std::move(buckets_config)),
      buckets_sender_(buckets_sender) {
  buckets_.reserve(buckets_config->OverflowBucket() + 1);
}

void IntegerBuckets::AddInteger(int64_t val) {
  uint32_t index = buckets_config_->BucketIndex(val);
  buckets_[index] += 1;
}

void IntegerBuckets::Send() {
  std::vector<uint32_t> buckets;
  buckets.reserve(buckets_.size());
  std::swap(buckets_, buckets);
  buckets_sender_(&buckets, [this, &buckets](void) {
    for (size_t i = 0; i < buckets.size(); i++) {
      this->buckets_[i] += buckets[i];
    }
  });
}

}  // namespace config
}  // namespace cobalt
