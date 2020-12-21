// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_PRIVACY_COUNT_MIN_H_
#define COBALT_SRC_ALGORITHMS_PRIVACY_COUNT_MIN_H_

#include <cstdint>
#include <string>
#include <vector>

#include "src/lib/statusor/statusor.h"
#include "src/lib/util/status.h"

namespace cobalt {

// Implements Count-Min Sketch.
//
// The count-min sketch represents a distribution of hashable observations as |num_hashes| arrays
// of size |num_cells_per_hash|. It relies on a fixed choice of |num_hashes| hash functions mapping
// the observation space into the range [0,..., |num_cells_per_hash|].
//
// This implementation flattens the representation into a single vector of integer-valued cells.
// The cell index range corresponding the kth hash function begins at (k * |num_cells_per_hash|) and
// ends (inclusive) at ((k + 1) * |num_cells_per_hash| - 1).
//
// Incrementing the count for an observation |data| has the effect of incrementing the |num_hashes|
// cells in the set
//    cells(|data|) = { (k * num_cells_per_hash + h_k(|data|)) for k = {1, ..., |num_hashes|} }.
//
// To estimate the recorded count for |data|, CountMin computes the minimum value of the cells in
// cells(|data|).
class CountMin {
 public:
  CountMin(size_t num_cells_per_hash, size_t num_hashes);

  CountMin(size_t num_cells_per_hash, size_t num_hashes, std::vector<uint64_t> cells);

  // Returns the number of cells in the sketch.
  [[nodiscard]] size_t size();

  // Increments the number of observations of |data| by |count|.
  void Increment(const std::string& data, uint64_t count);

  // Gets the estimated count for the specified |data|.
  [[nodiscard]] uint64_t GetCount(const std::string& data) const;

  // Increments the value at |cell_index| by |count|. Returns an error status if |cell_index| is not
  // a valid cell index.
  util::Status IncrementCell(size_t cell_index, uint64_t count);

  // Gets the value of the sketch cell with index |cell_index|. Returns an error status if
  // |cell_index| is not a valid cell index.
  [[nodiscard]] lib::statusor::StatusOr<uint64_t> GetCellValue(size_t cell_index) const;

 private:
  // Increments the number of observations of |data| which has length |len| by |count|.
  void Increment(const char* data, size_t len, uint64_t count);

  // Gets the estimated count for the specified |data| which has length |len|.
  [[nodiscard]] uint64_t GetCount(const char* data, size_t len) const;

  // Returns the index in the sketch cells of the |data| of length |len| for hash function
  // |hash_index|.
  size_t GetSketchCell(const char* data, size_t len, size_t hash_index) const;

  size_t num_cells_per_hash_;
  size_t num_hashes_;
  std::vector<uint64_t> cells_;
};

}  // namespace cobalt
#endif  // COBALT_SRC_ALGORITHMS_PRIVACY_COUNT_MIN_H_
