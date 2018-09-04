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

#ifndef COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_
#define COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_

#include <vector>

#include "third_party/eigen/Eigen/SparseCore"
#include "third_party/lossmin/lossmin/eigen-types.h"

namespace cobalt {
namespace rappor {

// MinimizerData stores the data from the lossmin minimizer after run
struct MinimizerData {
  bool converged;

  bool reached_solution;

  bool reached_last_lasso_subproblem;

  int num_epochs_run;

  double l1;

  double l2;

  double convergence_threshold;
};

void PrepareSecondStepMatrix(lossmin::InstanceSet* second_step_matrix,
                             const std::vector<int>& second_step_cols,
                             const lossmin::InstanceSet& full_matrix,
                             int num_cohorts, int num_hashes);

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_
