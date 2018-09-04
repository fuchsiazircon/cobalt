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

#ifndef COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_H_
#define COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_H_

#include <vector>

#include "algorithms/rappor/rappor_analyzer_utils.h"
#include "third_party/eigen/Eigen/SparseCore"
#include "third_party/lossmin/lossmin/eigen-types.h"
#include "third_party/lossmin/lossmin/losses/inner-product-loss-function.h"
#include "third_party/lossmin/lossmin/minimizers/gradient-evaluator.h"
#include "third_party/lossmin/lossmin/minimizers/parallel-boosting-with-momentum.h"

namespace cobalt {
namespace rappor {

class LassoRunner {
 public:
  explicit LassoRunner(const lossmin::InstanceSet*,
                       MinimizerData* minimizer_data);

  // Runs the firt step of RAPPOR. That is, runs the lasso path, i.e.
  // computes the solutions to a sequence of lasso subproblems:
  // min 1/(2N) || A * x - y ||_2^2 + l1_i * || x ||_1 + 1/2 * l2 * || x ||_2^2,
  // with varibale x, and decreasing values of l1 penalty:
  // l1_1 > l1_2 > l2_3 > ... > l1_n. The l2 penalty is meant to be
  // insignificant and is introduced for stability reasons (so l2 << l1_n).
  // A == candidate_matrix_ and y == |as_label_set|,  N is
  // equal to the number of rows of A.
  //
  // The solution to each problem gives a "warm start" for the next one.
  // Initially, x == 0, and l1_1 is the smallest value such that x == 0 is the
  // solution to the first subproblem. The value of n and l1_n / l1_1 ratio are
  // defined inside the function,
  //
  // The lasso path is linear, meaning that the difference between the lasso
  // penalties of each two consecutive subproblems is constant (so l1_i -
  // l1_(i+1) is the same for all i).
  //
  // If i is encountered such that the solution x of the i-th problem satisfies:
  // || x ||_1 >= |max_solution_1_norm| or || x ||_0 >= |max_nonzero_coeffs|, or
  // if i == n, then the lasso problem with l1_i is solved with a different
  // (possibly better) accuracy (set inside the function), and the
  // the solution itdelf is written at
  // |est_candidate_weights|.
  //
  // Computing a lasso path (though not necessarily
  // linear) is the standard way to perform lasso computations and has a number
  // of advantages cited in literature. It is more numerically stable and more
  // efficient than computing just the last problem; it gives the entire path of
  // solutions and therefore can be used to choose the most meaningful value of
  // penalty (in our case we do not really know it a priori). The number of
  // nonzero coefficients of x (|| x ||_0) will be increasing as i increases.
  //
  // Note(bazyli): the logarithmic path is a possible alternative to the linear
  // path (it is used by the R glmnet library); in it, the l1_i form a geometric
  // rather than arithmetic sequence, with l1_(i+1)/l1_1 being constant and
  // smaller than 1.0. I found, however, that even though it typically results
  // in less problems solved, it often introduces (too) many nonzero
  // coefficients in the initial subproblems of the lasso path. Since we are
  // interested in heavy hitters, we may not need to run the entire path and
  // want to be more conservative as to how quickly the new nonzero coefficients
  // are identified.
  void RunFirstRapporStep(const int max_nonzero_coeffs,
                          const double max_solution_1_norm,
                          const lossmin::LabelSet& as_label_set,
                          lossmin::Weights* est_candidate_weights,
                          std::vector<int>* second_step_cols);
  // Runs the second step of RAPPOR. Solves the problems
  // min 1/(2N) || A * x - y_i ||_2^2 + |l1| * || x ||_1 + 1/2 * |l2| * || x
  // ||_2^2 with variable x, where A == |instances|, y_i == |as_label_set| +
  // err_i, for i = 1,2,..., |num_runs|. Here, (err_i)_j is a Gaussian error
  // with standard deviation equal to |est_stand_errs|[j]. All (err_i)_j, are
  // independent. N is equal to the number of rows of A.
  //
  // It then computes the standard errors ex_j from all runs for each of x_j.
  // Then the mean x from all num_runs is written to
  // |exact_est_candidate_weights|. (If none of the problems converged, then
  // unchanged |est_candidate_weights| will be written). The standard errors are
  // written to |est_candidate_errors|. (However, if less than 5 problems
  // converged, then standard errors are set to zero.)
  //
  // The problem is repeatedly solved using the parallel boosting with momentum
  // algorithm with |est_candidate_weights| as the initial guess.
  // TODO(bazyli) We can try to use QR in the same way instead or think if
  // (pseudo?) inversion is an option.
  void GetExactValuesAndStdErrs(const double l1,
                                const lossmin::Weights& est_candidate_weights,
                                const std::vector<double>& est_standard_errs,
                                const lossmin::InstanceSet& instances,
                                const lossmin::LabelSet& as_label_set,
                                lossmin::Weights* exact_est_candidate_weights,
                                lossmin::Weights* est_candidate_errors);

 private:
  // Constants used by the lossmin minimizers in both steps of RAPPOR
  // in Analyze (RunFirstRapporStep and GetExactValuesAndStdErrs).
  // They are meant to be generic so modify them with caution.

  // kZeroThreshold is the (relative) proportion below which we assume a
  // candidate count to be effectively zero; that is, we assume a candidate to
  // be zero if its estimated count is below kZeroThreshold of the
  // bit_counter_.num_observations(). It cannot be exactly zero for
  // performance reasons (also, exact zero makes little if any sense
  // numerically). Also, smaller values might be more difficult for individual
  // runs of the minimizer.
  // You can change kZeroThreshold to the value you think is best (smaller
  // than what you would deem negligible); however, do not get close to double
  // presicion accuracy (1e-16).
  static constexpr double kZeroThreshold = 1e-6;
  // kL2toL1Ratio is the ratio between l1 and l2 penalty.
  // Although pure lasso (or linear regression) does not include any l2 penalty,
  // a tiny bit can improve stability. A value of kL2toL1Ratio less or equal to
  // 1e-2 should not affect the interpretation of the solution.
  static constexpr double kL2toL1Ratio = 1e-3;
  // kLossEpochs denotes how often the current objective value is recorded in
  // the solver (it will be recorded every kLossEpochs epochs).
  // kConvergenceMeasures denotes how often the minimizer checks convergence:
  // the algorithm will check convergence
  // every (kLossEpochs * kConvergenceEpochs) epochs and terminate if at least
  // one of the following is true.
  // 1. The minimizer reached the solution up to the accuracy defined by
  // minimizer.covergence_threshold(). In this case,
  // minimizer.reached_solution() == true and minimizer.converged() == true.
  // 2. The algorithm stopped improving as measured by the
  // simple convergence check of the minimizer.
  // In this case, minimizer.converged() == true.
  // kLossEpochs and kConvergenceEpochs must be positive (and
  // probably both not larger than 10). Also, kLossEpochs <=
  // kConvergenceEpochs makes more sense.
  static constexpr double kLossEpochs = 5;
  static constexpr double kConvergenceMeasures = 10;
  // alpha_ is a constant from parallel boosting with momentum paper,
  // must be 0 < alpha_ < 1; lossmin library default initial choice is 0.5,
  // but we need to be able to reset this value in minimizer if needed.
  static constexpr double alpha_ = 0.5;
  // kMinConvergenceThreshold is an absolute lower bound for the convergence
  // thresholds in the algorithm; It should be something within a couple of
  // orders of magnitude of the double precision (reasonable values may be
  // between 1e-12 and 1e-14). This is introduced because convergence thresholds
  // are computed relatively to the initial gradient norm and so they might be
  // too low if the initial guess is very good.
  static constexpr double kMinConvergenceThreshold = 1e-12;

  const Eigen::SparseMatrix<double, Eigen::RowMajor>* matrix_;

  // Random device (used for generating Gaussian noise in
  // GetSignificantNonZeros)
  std::random_device random_dev_;

  MinimizerData* minimizer_data_;
};

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_LASSO_RUNNER_H_
