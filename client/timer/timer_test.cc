// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/timer/timer.h"

#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace client {

TEST(ClientTimerTests, ValidationEmptyTimerId){
  EXPECT_FALSE(isValidTimerArguments(/*timer_id=*/ "", /*timer_s=*/ 10));
}

TEST(ClientTimerTests, ValidationTimeoutTooLong){
  EXPECT_FALSE(isValidTimerArguments(/*timer_id=*/ "test", /*timer_s=*/ 301));
}

TEST(ClientTimerTests, ValidationValidArguments){
  EXPECT_TRUE(isValidTimerArguments(/*timer_id=*/ "test", /*timer_s=*/ 10));
}

} // client
} // cobalt