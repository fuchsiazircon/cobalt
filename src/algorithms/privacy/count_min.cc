// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/algorithms/privacy/count_min.h"

#include <iostream>

#include "src/algorithms/privacy/hash.h"
#include "src/logging.h"

namespace cobalt {

CountMin::CountMin(size_t num_cells_per_hash, size_t num_hashes)
    : num_cells_per_hash_(num_cells_per_hash),
      num_hashes_(num_hashes),
      cells_(num_cells_per_hash * num_hashes, 0u) {}

CountMin::CountMin(size_t num_cells_per_hash, size_t num_hashes, std::vector<uint64_t> cells)
    : num_cells_per_hash_(num_cells_per_hash), num_hashes_(num_hashes), cells_(std::move(cells)) {
  CHECK_EQ(cells_.size(), num_cells_per_hash_ * num_hashes_);
}

size_t CountMin::size() { return cells_.size(); }

void CountMin::Increment(const std::string& data, uint64_t count) {
  Increment(data.data(), data.size(), count);
}

void CountMin::Increment(const char* data, size_t len, uint64_t count) {
  for (size_t i = 0; i < num_hashes_; ++i) {
    cells_[GetSketchCell(data, len, i)] += count;
  }
}

uint64_t CountMin::GetCount(const std::string& data) const {
  return GetCount(data.data(), data.size());
}

uint64_t CountMin::GetCount(const char* data, size_t len) const {
  uint64_t min_count = 0;
  for (size_t i = 0; i < num_hashes_; ++i) {
    uint64_t count = cells_[GetSketchCell(data, len, i)];
    if (count < min_count || i == 0) {
      min_count = count;
    }
  }
  return min_count;
}

util::Status CountMin::IncrementCell(size_t cell_index, uint64_t count) {
  if (cell_index >= cells_.size()) {
    return util::Status(util::OUT_OF_RANGE, "cell index is out of range.");
  }
  cells_[cell_index] += count;
  return util::Status::OK;
}

lib::statusor::StatusOr<uint64_t> CountMin::GetCellValue(size_t cell_index) const {
  if (cell_index >= cells_.size()) {
    return util::Status(util::OUT_OF_RANGE, "cell index is out of range.");
  }
  return cells_[cell_index];
}

size_t CountMin::GetSketchCell(const char* data, size_t len, size_t hash_index) const {
  return hash_index * num_cells_per_hash_ +
         TruncatedDigest(reinterpret_cast<const uint8_t*>(data), len, hash_index, num_hashes_);
}

}  // namespace cobalt
