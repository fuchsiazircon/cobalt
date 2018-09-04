// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

namespace cobalt {
namespace rappor {

void RapporAnalyzerTest::SetLassoRunner(
    const InstanceSet* matrix) {
  lasso_runner_.reset(new LassoRunner(matrix));
}

void RapporAnalyzerTest::CheckSolutionCorrectness(
    const LabelSet& right_hand_side, const Weights& results) {
  // Get the penalty paramaters.
  const double l1 = lasso_runner_->minimizer_data_.l1;
  const double l2 = lasso_runner_->minimizer_data_.l2;
  // Reference to the problem matrix.
  const Eigen::SparseMatrix<double, Eigen::RowMajor>& A_matrix =
      lasso_runner_->matrix_;

  EXPECT_EQ(lasso_minimizer_->minimizer_data_.converged, true);
  EXPECT_GE(l1, 0);
  EXPECT_GE(l2, 0);
  EXPECT_GT(l1,l2); // TODO(bazyli): not specified in docs though
  EXPECT_GT(lasso_minimizer_->minimizer_data_.convergence_threshold, 1e-16);
  EXPECT_GT(lasso_minimizer_->minimizer_data_.num_epochs_run, 0);

  // Compute the gradient = A^T * (A * x - y) + l2 * x.
  EXPECT_EQ(righ_hand_side.size(), A_matrix.rows());
  EXPECT_EQ(results.size(), A_matrix.cols());
  Eigen::VectorXd gradient =
      A_matrix.transpose() * (A_matrix * results - righ_hand_side);
  // Scale regression part of the gradient
  gradient /= A_matrix.rows();
  gradient += l2 * candidate_estimates;

  // Check the KKT condition.
  Eige::VectorXd estimate_error;
  estimate_error =
      ((result.array() >= zero_threshold).select(gradient.array() + l1, 0))
          .matrix();
  estimate_error +=
      ((result.array() <= -zero_threshold).select(gradient.array() - l1, 0))
          .matrix();
  estimate_error += ((abs(result.array()) < zero_threshold)
                         .select(abs(gradient.array() - l1), 0)
                         .max(0))
                        .matrix();
  // The next test is lax because the algorithm could have converged before
  // reaching the solution.
  EXPECT_LE(estimate_error.norm() / results.size(), 1e-3);
}

/*
  std::ostringstream kkt_stream;
  LOG(ERROR) << "Analyzing the minimizer data";
  LOG(ERROR) << "Converged? " << analyzer_->minimizer_data_.converged;
  LOG(ERROR) << "How many epochs? "
             << analyzer_->minimizer_data_.num_epochs_run;
  LOG(ERROR) << "Final l1 penalty == " << analyzer_->minimizer_data_.l1;
  LOG(ERROR) << "Checking solution correctness at each coordinate ...";
  // Check the KKT condition for each coordinate
  int num_errs = 0;
  for (size_t i = 0; i < num_candidates; i++) {
    float x_i = candidate_estimates(i);
    float grad_i = gradient(i);
    if ((std::abs(x_i) < tol_cand && std::abs(grad_i) > l1 + tol_grad) ||
        (x_i > tol_cand && std::abs(grad_i + l1) > tol_grad) ||
        (x_i < -tol_cand && std::abs(grad_i - l1) > tol_grad)) {
      kkt_stream << "Solution is not a minimizer at tolerance == " << tol_grad
                 << " because x_k == " << x_i
                 << " and grad_k == " << grad_i << " at k == " << i
                 << " while l1 == " << l1 << std::endl;
      num_errs++;
    }
  }
  LOG(ERROR) << kkt_stream.str();
  LOG(ERROR) << "All coordinates examined. Found " << num_errs
             << " coordinates violating optimality conditions.";
  EXPECT_EQ(num_errs, 0);

  // Report also the measure of total violation of KKT condition
  Eigen::VectorXd kkt_violation = (candidate_estimates.array() >= tol_cand)
                                      .select(gradient.array() + l1, 0)
                                      .matrix();
  kkt_violation += (candidate_estimates.array() <= -tol_cand)
                       .select(gradient.array() - l1, 0)
                       .matrix();
  kkt_violation += ((abs(candidate_estimates.array()) < tol_cand)
                        .select(abs(gradient.array()) - l1, 0)
                        .max(0))
                       .matrix();
  LOG(ERROR) << "The total measure of KKT condition violation == "
             << kkt_violation.norm() / num_candidates;
}
*/

}  // namespace rappor
}  // namespace cobalt
