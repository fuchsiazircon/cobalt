// Copyright 2018 The Fuchsia Authors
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

#include "algorithms/rappor/rappor_analyzer_utils.h"

#include <vector>

namespace cobalt {
namespace rappor {

void PrepareSecondStepMatrix(lossmin::InstanceSet* second_step_matrix,
                             const std::vector<int>& second_step_cols,
                             const lossmin::InstanceSet& full_matrix,
                             int num_cohorts, int num_hashes) {
  // We will construct the matrix from triplets which is simple and efficient.
  const uint32_t second_step_num_candidates = second_step_cols.size();
  const int nonzero_matrix_entries =
      num_cohorts * num_hashes * second_step_num_candidates;
  std::vector<Eigen::Triplet<double>> second_step_matrix_triplets;
  second_step_matrix_triplets.reserve(nonzero_matrix_entries);

  // Construct a ColMajor copy of candidate_matrix_ format to iterate over
  // columns efficiently, and form the triplets.
  Eigen::SparseMatrix<double, Eigen::ColMajor> candidate_matrix_col_major =
      full_matrix;
  for (uint32_t col_i = 0; col_i < second_step_num_candidates; col_i++) {
    // Iterate over column corresponding to this candidate and update
    // triplets.
    for (Eigen::SparseMatrix<double, Eigen::ColMajor>::InnerIterator it(
             candidate_matrix_col_major, second_step_cols[col_i]);
         it; ++it) {
      second_step_matrix_triplets.push_back(
          Eigen::Triplet<double>(it.row(), col_i, it.value()));
    }
  }

  // Build the second step matrix.
  second_step_matrix->setFromTriplets(second_step_matrix_triplets.begin(),
                                      second_step_matrix_triplets.end());
}

}  // namespace rappor
}  // namespace cobalt
