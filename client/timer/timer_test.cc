// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/timer/timer.h"

#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace client {

TEST(ClientTimerTests, ValidationZeroMetricId){
  EXPECT_FALSE(isValidMetricArguments(/*metric_id=*/ 0, /*encoding_id=*/ 1));
}

TEST(ClientTimerTests, ValidationZeroEncodingId){
  EXPECT_FALSE(isValidMetricArguments(/*metric_id=*/ 1, /*encoding_id=*/ 0));
}

TEST(ClientTimerTests, ValidationValidMetricArguments){
  EXPECT_TRUE(isValidMetricArguments(/*metric_id=*/ 1, /*encoding_id=*/ 1));
}

TEST(ClientTimerTests, ValidationEmptyTimerId){
  EXPECT_FALSE(isValidTimerArguments(/*timer_id=*/ "", /*timer_s=*/ 10));
}

TEST(ClientTimerTests, ValidationTimeoutTooLong){
  EXPECT_FALSE(isValidTimerArguments(/*timer_id=*/ "test", /*timer_s=*/ 301));
}

TEST(ClientTimerTests, ValidationValidTimerArguments){
  EXPECT_TRUE(isValidTimerArguments(/*timer_id=*/ "test", /*timer_s=*/ 10));
}

} // client
} // cobalt