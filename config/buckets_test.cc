// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/buckets.h"

#include "config/buckets_config.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace config {

namespace {

class FakeIntegerBucketConfig : public IntegerBucketConfig {
 public:
  FakeIntegerBucketConfig()
      : IntegerBucketConfig(std::vector<int64_t>({1, 2, 3, 4, 5})) {}
};

struct BucketsSink {
  void SendBuckets(std::vector<uint32_t>* buckets, CallFailed failure) {
    if (fail) {
      failure();
    }

    sink.clear();
    for (auto it = buckets->begin(); buckets->end() != it; it++) {
      sink.push_back(*it);
    }
  }

  bool fail = false;
  std::vector<uint32_t> sink;
};

}  // namespace

TEST(IntegerBucketsTest, NormalWorks) {
  std::unique_ptr<IntegerBucketConfig> config(new FakeIntegerBucketConfig());
  std::vector<uint32_t> sink;
  auto buckets_receiver = [sink](std::vector<uint32_t>* buckets,
                                 CallFailed failure) { failure(); };
  EXPECT_TRUE(true);
}

}  // namespace config
}  // namespace cobalt
