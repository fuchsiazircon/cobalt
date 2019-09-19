// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/protected_fields.h"

#include <sstream>
#include <string>
#include <thread>

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::util {

TEST(ProtectedFields, BasicFunctionality) {
  struct SafeField {
    int protected_int;
  };
  ProtectedFields<SafeField> protected_fields;
  protected_fields.lock()->protected_int = 100;
  ASSERT_EQ(100, protected_fields.const_lock()->protected_int);
}

TEST(ProtectedFields, StressTest) {
  std::vector<std::thread> threads;
  struct SafeField {
    int protected_int = 0;
    std::string protected_str = "";
  };
  ProtectedFields<SafeField> protected_fields;
  for (auto i = 0; i < 100; i += 1) {
    threads.emplace_back(std::thread([i, &protected_fields]() {
      auto fields = protected_fields.lock();
      fields->protected_int += 10;
      std::stringstream ss;
      ss << "Thread: " << i;
      fields->protected_str = ss.str();
    }));
  }
  for (auto &thread : threads) {
    thread.join();
  }

  ASSERT_EQ(100 * 10, protected_fields.const_lock()->protected_int);
  ASSERT_NE("", protected_fields.const_lock()->protected_str);
}

}  // namespace cobalt::util
