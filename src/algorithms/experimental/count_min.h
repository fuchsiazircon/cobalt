// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_
#define COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_

#include <cstdint>
#include <string>
#include <vector>

namespace cobalt {

class CountMin {
 public:
  CountMin(size_t width, size_t depth);

  CountMin(size_t width, size_t depth, const std::vector<uint32_t>& data);

  void Increment(const char* data, size_t len, int num);

  void Increment(const char* data, size_t len);

  void Increment(const std::string& data, int num);

  void Increment(const std::string& data);

  uint32_t GetCount(const char* data, size_t len) const;

  uint32_t GetCount(const std::string& data) const;

  const std::vector<uint32_t>* GetCells() const;

 private:
  size_t GetCell(const char* data, size_t len, uint64_t index) const;

  size_t width_;
  size_t depth_;
  std::vector<uint32_t> cells_;
};

}  // namespace cobalt
#endif  // COBALT_SRC_ALGORITHMS_EXPERIMENTAL_COUNT_MIN_H_
