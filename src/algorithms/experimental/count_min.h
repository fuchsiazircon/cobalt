// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_
#define COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_

#include <cstdint>
#include <string>
#include <vector>

namespace cobalt {

// Implements Count-Min Sketch.
class CountMin {
 public:
  CountMin(size_t width, size_t depth);

  CountMin(size_t width, size_t depth, std::vector<uint32_t> cells);

  // Increment the number of observations of data by num.
  void Increment(const char* data, size_t len, int num);

  // Increment the number of observations of data by 1.
  void Increment(const char* data, size_t len);

  // Increment the number of observations of data by num.
  void Increment(const std::string& data, int num);

  // Increment the number of observations of data by 1.
  void Increment(const std::string& data);

  // Get the estimated count for the specified data.
  [[nodiscard]] uint32_t GetCount(const char* data, size_t len) const;

  // Get the estimated count for the specified data.
  [[nodiscard]] uint32_t GetCount(const std::string& data) const;

  // Return a pointer to the cells of the sketch.
  [[nodiscard]] const std::vector<uint32_t>* GetCells() const;

 private:
  // Returns the index in the sketch cells of the data for hash function index.
  size_t GetCell(const char* data, size_t len, uint64_t index) const;

  size_t width_;
  size_t depth_;
  std::vector<uint32_t> cells_;
};

}  // namespace cobalt
#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_
