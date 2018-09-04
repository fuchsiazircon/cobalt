// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_
#define COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_

#include <vector>

#include "third_party/eigen/Eigen/SparseCore"
#include "util/lossmin/eigen-types.h"

using cobalt_lossmin::InstanceSet;

namespace cobalt {
namespace rappor {

void PrepareSecondRapporStepMatrix(InstanceSet* second_step_matrix,
                             const std::vector<int>& second_step_cols,
                             const InstanceSet& full_matrix,
                             int num_cohorts, int num_hashes);

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_UTILS_H_
