// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/algorithms/experimental/count_min.h"

#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt {

TEST(CountMin, Basic) {
  std::vector<std::pair<std::string, uint32_t>> test_cases = {
      {"Hello World", 100},
      {"Hallo Welt", 20},
      {"Hola Mundo", 73},
      {"Bonjour, Monde", 22},
  };
  CountMin count_min(2000, 10);
  for (auto test_case = test_cases.begin(); test_case != test_cases.end(); test_case++) {
    count_min.Increment(test_case->first, test_case->second);
  }

  for (auto test_case = test_cases.begin(); test_case != test_cases.end(); test_case++) {
    EXPECT_EQ(test_case->second, count_min.GetCount(test_case->first));
  }
}

TEST(CountMin, GetCells) {
  std::vector<std::pair<std::string, uint32_t>> test_cases = {
      {"Hello World", 100},
      {"Hallo Welt", 20},
      {"Hola Mundo", 73},
      {"Bonjour, Monde", 22},
  };
  CountMin count_min(2000, 10);
  for (auto test_case = test_cases.begin(); test_case != test_cases.end(); test_case++) {
    count_min.Increment(test_case->first, test_case->second);
  }

  auto count_min_cells = count_min.GetCells();
  CountMin count_min_copy(2000, 10, *count_min_cells);

  for (auto test_case = test_cases.begin(); test_case != test_cases.end(); test_case++) {
    EXPECT_EQ(test_case->second, count_min_copy.GetCount(test_case->first));
  }
}

}  // namespace cobalt
