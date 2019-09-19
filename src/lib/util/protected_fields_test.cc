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
  struct SafeFields {
    int protected_int = 0;
    std::string protected_str = "";
  };
  ProtectedFields<SafeFields> protected_fields;

  // Force lock contention.
  auto locked_fields = protected_fields.const_lock();
  for (auto i = 0; i < 100; i += 1) {
    threads.emplace_back(std::thread([i, &protected_fields]() {
      auto fields = protected_fields.lock();
      fields->protected_int += 10;
      std::stringstream ss;
      ss << "Thread: " << i;
      fields->protected_str = ss.str();
    }));
  }

  // Nothing should have changed yet, since the lock has been held since before the threads started.
  ASSERT_EQ(0, locked_fields->protected_int);
  ASSERT_EQ("", locked_fields->protected_str);
  locked_fields.unlock();

  for (auto &thread : threads) {
    thread.join();
  }

  ASSERT_EQ(100 * 10, protected_fields.const_lock()->protected_int);
  ASSERT_NE("", protected_fields.const_lock()->protected_str);
}

TEST(RWProtectedFields, StressTest) {
  std::vector<std::thread> threads;
  struct SafeField {
    int value = 0;
  };
  RWProtectedFields<SafeField> rw_protected_field;
  rw_protected_field.lock()->value = 15;

  ProtectedFields<int> counter;

  // Force lock contention;
  auto locked_counter = counter.lock();

  // Take the reader lock, the threads should be able to continue.
  auto locked_fields = rw_protected_field.const_lock();

  for (auto i = 0; i < 100; i += 1) {
    threads.emplace_back(std::thread([&counter, &rw_protected_field]() {
      auto fields = rw_protected_field.const_lock();
      *counter.lock() += fields->value;
    }));
  }

  locked_counter.unlock();

  for (auto &thread : threads) {
    thread.join();
  }

  ASSERT_EQ(15 * 100, *counter.lock());
}

}  // namespace cobalt::util
