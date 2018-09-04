// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_
#define COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_

#include <memory>

#include "algorithms/rappor/lasso_runner.h"
#include "third_party/eigen/Eigen/SparseCore"
#include "util/lossmin/eigen-types.h"

using cobalt_lossmin::InstanceSet;
using cobalt_lossmin::Weights;
using cobalt_lossmin::LabelSet;

namespace cobalt {
namespace rappor {

class LassoRunnerTest : public ::testing::Test {
 protected:
  void SetLassoRunner(const InstanceSet* matrix);

  // Checks correctness of the solution to a single lasso problem stored in
  // |results|. lasso_runner_ must store the minimizer data.
  void CheckSolutionCorrectness(const LabelSet& right_hand_side,
                                const Weights& results);

  std::unique_ptr<LassoRunner> lasso_runner_;
};

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_
