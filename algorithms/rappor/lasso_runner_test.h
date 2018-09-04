// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_
#define COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_

#include "algorithms/rappor/lasso_runner.h"
#include "third_party/eigen/Eigen/SparseCore"

namespace cobalt {
namespace rappor {

class LassoRunnerTest : public ::testing::Test {
 protected:
  void SetLassoRunner(
      const Eigen::SparseMatrix<double, Eigen::RowMajor>* matrix);

  // Checks correctness of the solution to a single lasso problem stored in
  // |results|. 
  void CheckSolutionCorrectness(const Eigen::VectorXd& right_hand_side,
                                const Eigen::VectorXd& results);

  std::unique_ptr<LassoRunner> lasso_runner_;
};

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_TEST_H_