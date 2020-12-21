// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/algorithms/privacy/count_min.h"

#include <gtest/gtest.h>

#include "src/lib/statusor/status_macros.h"

namespace cobalt {

TEST(CountMin, IncrementStringAndGetCount) {
  std::vector<std::pair<std::string, uint32_t>> test_cases = {
      {"Hello World", 100},
      {"Hallo Welt", 20},
      {"Hola Mundo", 73},
      {"Bonjour, Monde", 22},
  };
  CountMin count_min(2000, 10);
  for (auto [data, count] : test_cases) {
    count_min.Increment(data, count);
  }

  for (auto [data, count] : test_cases) {
    EXPECT_EQ(count, count_min.GetCount(data));
  }
}

TEST(CountMin, IncrementCellAndGetValue) {
  size_t num_cells_per_hash = 3;
  size_t num_hashes = 2;
  CountMin count_min(num_cells_per_hash, num_hashes);
  ASSERT_EQ(count_min.size(), num_cells_per_hash * num_hashes);

  std::vector<uint64_t> expected_sketch;
  for (size_t i = 0; i < count_min.size(); ++i) {
    auto count = static_cast<uint64_t>(i);
    count_min.IncrementCell(i, count);
    count_min.IncrementCell(i, count);
    expected_sketch.push_back(2 * count);
  }

  for (size_t i = 0; i < count_min.size(); ++i) {
    uint64_t cell_value;
    CB_ASSERT_OK_AND_ASSIGN(cell_value, count_min.GetCellValue(i));
    EXPECT_EQ(expected_sketch[i], cell_value);
  }
}

}  // namespace cobalt
