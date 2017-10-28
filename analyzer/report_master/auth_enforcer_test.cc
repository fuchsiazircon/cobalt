// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "analyzer/report_master/auth_enforcer.h"

#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {
namespace analyzer {

TEST(GoogleEmailAuthEnforcerTest, CheckGoogleEmail) {
  GoogleEmailEnforcer e;
  ASSERT_TRUE(e.CheckGoogleEmail("alex@google.com"));

  // Usernames are a maximum of 14 letters long.
  ASSERT_FALSE(e.CheckGoogleEmail("abcdefghiwqwera@google.com"));
  ASSERT_TRUE(e.CheckGoogleEmail("abcdefghiwqwer@google.com"));

  // Emails must include an @.
  ASSERT_FALSE(e.CheckGoogleEmail("alexgoogle.com"));

  // Emails must only contain lower case characters.
  ASSERT_FALSE(e.CheckGoogleEmail("alexA@google.com"));

  // Only accept google.com email addresses.
  ASSERT_FALSE(e.CheckGoogleEmail("alex@gmail.com"));
}

}  // namespace analyzer
}  // namespace cobalt
