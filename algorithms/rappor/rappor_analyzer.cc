// Copyright 2017 The Fuchsia Authors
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

#include "algorithms/rappor/rappor_analyzer.h"

#include <glog/logging.h>
#include <algorithm>
#include <random>

#include "algorithms/rappor/rappor_encoder.h"
#include "third_party/lossmin/lossmin/losses/inner-product-loss-function.h"
#include "third_party/lossmin/lossmin/minimizers/gradient-evaluator.h"
#include "third_party/lossmin/lossmin/minimizers/parallel-boosting-with-momentum.h"
#include "util/crypto_util/hash.h"
#include "util/log_based_metrics.h"

namespace cobalt {
namespace rappor {

// Stackdriver metric contants
namespace {
const char kAnalyzeFailure[] = "rappor-analyzer-analyze-failure";
}  // namespace

using crypto::byte;

RapporAnalyzer::RapporAnalyzer(const RapporConfig& config,
                               const RapporCandidateList* candidates)
    : bit_counter_(config), config_(bit_counter_.config()) {
  candidate_map_.candidate_list = candidates;
  // candidate_map_.candidate_cohort_maps remains empty for now. It
  // will be populated by BuildCandidateMap.
}

bool RapporAnalyzer::AddObservation(const RapporObservation& obs) {
  VLOG(5) << "RapporAnalyzer::AddObservation() cohort=" << obs.cohort();
  return bit_counter_.AddObservation(obs);
}

grpc::Status RapporAnalyzer::Analyze(
    std::vector<CandidateResult>* results_out) {
  CHECK(results_out);

  // TODO(rudominer) Consider inserting here an analysis of the distribution
  // of the number of Observations over the set of cohorts. The mathematics
  // of our algorithm below assumes that this distribution is uniform. If
  // it is not uniform in practice this may indicate a problem with client-
  // side code and we may wish to take some corrective action.

  auto status = BuildCandidateMap();
  if (!status.ok()) {
    return status;
  }

  // This is the right-hand side vector b from the equation Ax = b that
  // we are estimating. See comments on the declaration of
  // ExtractEstimatedBitCountRatios() for a description of this vector.
  Eigen::VectorXf est_bit_count_ratios;
  std::vector<float> est_std_errors;
  ExtractEstimatedBitCountRatiosAndStdErrors(&est_bit_count_ratios,
                                             &est_std_errors);

  ///////////////////////////////////////////////////////////////////////////
  // Note(rudominer) The code below is a temporary proof-of-concept.
  // It is not intended to be used for Cobalt production. The goal is to
  // estimate a solution to Ax=b where A is the candidate_matrix_ and b is
  // the est_bit_count_ratios vector. Below we use the
  // ParallelBoostingWithMomentum minimizer from the lossmin library with a
  // LinearRegressionLossFunction. Although this code gives seemingly good
  // results in very simple test situations, I have no confidence that
  // this implementation is correct and I fully expect this code to be
  // rewritten by somebody more expert than me on this topic.
  // The purpose of this code is mostly to act as a starting point
  // and in particular to indicate how the lossmin and Eigen libraries may be
  // integrated into this class.
  //
  // TODO(mironov) Rewrite this code to be what we actually want.
  //
  ///////////////////////////////////////////////////////////////////////////

  // Note(rudominer) The GradientEvaluator constructor takes a
  // const LabelSet& parameter but est_bit_count_ratios is a
  // VectorXf. These types are different:
  // LabelSet = Matrix<float, Dynamic, Dynamic, RowMajor>
  // VectorXf = Matrix<float, Dynamic, 1>
  // These are different in two ways: VectorXf has a static number of columns
  // and VectorXf uses ColumnMajor order.
  // Here we copy est_bit_count_ratios to a label set before passing it to
  // the GradientEvaluator. This works fine. Some notes about this:
  // (1) Eigen defines copy constructors that do the right thing.
  // (2) There is no compilation error if we pass est_bit_count_ratios directly
  //     to the GradientEvaluator constructor. Somehow this works--I'm not sure
  //     why. But doing this leads to some unknown memory corruption which
  //     causes very bad non-deterministic runtime behavior. Be careful not
  //     to do this.
  // (3) We could avoid doing a copy here by just declaring est_bit_count_ratios
  //     as a LabelSet to begin with. But I don't like doing this because it
  //     makes the code less understandable to define a known column vector
  //     as a matrix with a dynamic number of columns in RowMajor order.
  lossmin::LabelSet as_label_set = est_bit_count_ratios;
  lossmin::LinearRegressionLossFunction loss_function;
  lossmin::GradientEvaluator grad_eval(candidate_matrix_, as_label_set,
                                       &loss_function);
  // In the first step, we compute the lasso path. That is,
  // we compute the solutions to a sequence of lasso problems
  // with decreasing values of l1 penalty. The solution to each problem gives a
  // "warm start" for the next one. (The initial, largest value of l1 is the
  // smallest value such that the solution to the lasso problem is zero. This
  // value of l1 is equal to the infinity norm of the unpenalized objective
  // gradient at zero). This is the standard way to compute lasso and has a
  // number of advantages cited in literature. It is more numerically stable and
  // more efficient than computing just the last step; it gives the entire path
  // of solutions and therefore can be used to choose the most meaningful value
  // of penalty (in our case we do not know it a priori at all).

  // Initialize the solution vector to zero vector for lasso path.
  const int num_candidates = candidate_matrix_.cols();
  lossmin::Weights est_candidate_weights =
      lossmin::Weights::Constant(num_candidates, 0.0);

  // Construct the minimizer with zero penalty (we will set penalties later).
  // Also compute initial gradient (this will be used to get initilal l1
  // penalty and convergence threshold).
  lossmin::ParallelBoostingWithMomentum minimizer(0.0, 0.0, grad_eval);
  lossmin::Weights initial_gradient = lossmin::Weights::Zero(num_candidates);
  minimizer.SparseInnerProductGradient(est_candidate_weights,
                                       &initial_gradient);

  // Set the parameters for the convergence algorithm.
  // kRelativeConvergenceThreshold is the improvement that we expect to achieve
  // at convergence, relative to initial gradient. That is, if ||g|| is the
  // initial 2-norm norm of the gradient, we expect the final (i.e. after the
  // last lasso step) total measure of KKT violation to be equal to
  // kRelativeConvergenceThreshold * ||g||. Value smaller than 1e-8 gives a full
  // (single precision) convergence and is probably overshooting because the
  // purpose of the first step is mostly to identify potential nonzero
  // coeefficients. Something between 1e-5 and 1e-7 should be totally enough.
  // Even larger value can be chosen for performance reasons. This accuracy will
  // be used only in the last step.
  // kRelativeInLassoPathConvergenceThreshold has the same interpretaion but
  // will be used inside the lasso path (before the last step). We probably want
  // to set this to be less restrictive (larger) than
  // kRelativeConvergenceThreshold for efficiency because the solutions inside
  // the lasso path serve as a "warm-up" before the last step; this step, on the
  // other hand, can be more accurate and should benefit more from "momentum"
  // computations in the algorithm.
  // Note: The absolute values of convergence
  // thresholds used in the algorithm are capped in case ||g|| is almost
  // zero in the first place (see below)
  const float kRelativeConvergenceThreshold = 1e-5;
  const float kRelativeInLassoPathConvergenceThreshold = 1e-3;
  // kZeroThreshold is the (relative) proportion below which we assume a
  // candidate count to be effectively zero; that is, we assume a candidate to
  // be zero if its estimated count is below kZeroThreshold of all hits. It
  // should not be exactly zero for performance reasons (also, exact zero makes
  // little if any sense numerically).
  const float kZeroThreshold = 1e-4;
  // kNumLassoSteps is the number of problems solved in the lasso path (the R
  // library glmnet default value is 100)
  const int kNumLassoSteps = 100;
  // kL1maxToL1minRatio  is the ratio between the first and the last l1 penalty
  // value in the lasso path; should probably be something between 1e-6 and
  // 1e-3. (the R library glmnet uses 1e-3 by default)
  const float kL1maxToL1minRatio = 1e-3;
  // kL2toL1Ratio is the ratio between l1 and l2 penalty.
  // Although pure lasso does not include any l2 penalty, a tiny bit can improve
  // stability. A value of kL2toL1Ratio less or equal to 1e-2 should not affect
  // the interpretation of the solution.
  const float kL2toL1Ratio = 1e-2;
  // kLossEpochs denotes how often the current objective value is recorded in
  // the solver (this only matters if kUseSimpleConvergenceCheck == true).
  // kConvergenceEpochs denotes how often the minimizer checks convergence.
  // If kUseSimpleConvergence == true, then the algorithm will check convergence
  // every (kLossEpochs * kConvergenceEpochs) epochs and terminate if the
  // relative change in the objective in the last kConvergenceEpochs recorded
  // values was sufficiently small to declare convergence. If
  // kUseSimpleConvergenceCheck == false, the algorithm will simply check every
  // kConvergenceEpochs if the KKT condition holds to declare convergence.
  // kLossEpochs and kConvergenceEpochs must be positive (and probably both not
  // larger than 10). Also, kLossEpochs <= kConvergenceEpochs makes more sense.
  // TODO(bazyli) lossmin currently does something slightly different
  const int kLossEpochs = 5;
  const int kConvergenceEpochs = 10;
  const bool kUseSimpleConvergenceCheck = false;
  const bool kInLassoPathUseSimpleConvergenceCheck = false;
  // kMaxEpochs denotes the limit on the total number of epochs (iterations)
  // run; the actual number can be up to two times larger (not including the
  // second step) because every individual lasso step (run of minimizer) has the
  // same bound and the total epochs count is updated after each lasso step.
  const int kMaxEpochs = 10000;
  // kMinNonzeroCoefficients is the minimum expected number of nonzero
  // coefficients in the solution. The final step of the lasso path will be
  // entered when this number of nonzeros (i.e. coefficients larger than
  // kZeroThreshold) have been identified in the algorithm; otherwise the
  // algorithm will perform all kNumLassoSteps; this number is
  // adjusted to 20% of all candidates if the total number of candidates is not
  // large enough (see below).
  const int kMinNonzeroCoefficients = 500;

  // Perform initializations based on the chosen parameters.
  const float l1max = initial_gradient.array().abs().maxCoeff();
  const float l1min = kL1maxToL1minRatio * l1max;
  const float l2 = kL2toL1Ratio * l1min;
  const float l1delta = (l1max - l1min) / kNumLassoSteps;
  const float initial_mean_gradient_norm =
      initial_gradient.norm() / num_candidates;
  const float kConvergenceThreshold = std::max(
      1e-12f, kRelativeConvergenceThreshold * initial_mean_gradient_norm);
  const float kInLassoPathConvergenceThreshold =
      std::max(1e-12f, kRelativeInLassoPathConvergenceThreshold *
                           initial_mean_gradient_norm);
  const int min_nonzero_coefficients =
      std::max(1, std::min(static_cast<int>(0.2 * num_candidates),
                           kMinNonzeroCoefficients));
  int total_epochs_run = 0;
  minimizer.set_zero_threshold(kZeroThreshold);
  minimizer.set_convergence_threshold(kInLassoPathConvergenceThreshold);
  minimizer.set_use_simple_convergence_check(
      kInLassoPathUseSimpleConvergenceCheck);
  minimizer.set_l2(l2);
  // Learning rates must be re-computed when l2 penalty changes
  minimizer.compute_and_set_learning_rates();

  LOG(ERROR) << "Initial gradient norm == " << initial_mean_gradient_norm;
  LOG(ERROR) << "Convergence Threshold" << kConvergenceThreshold;

  // Perform the lasso path computations
  std::vector<float> loss_history;
  int how_many_nonzero = 0;  // counter of identified nonzero coefficients
  int i = 0;
  // alpha is a constant from parallel boosting with momentum paper,
  // must be 0 < alpha < 1
  const float alpha = 0.5;
  for (; i < kNumLassoSteps + 1 && total_epochs_run < kMaxEpochs; i++) {
    minimizer.set_l1(l1max - i * l1delta);
    // Set minimizer parameters as in the parallel boosting with momentum paper
    minimizer.set_phi_center(est_candidate_weights);
    minimizer.set_converged(false);
    minimizer.set_alpha(alpha);
    minimizer.set_beta(1 - alpha);

    how_many_nonzero = 0;
    for (int i = 0; i < est_candidate_weights.size(); i++) {
      if (est_candidate_weights[i] > kZeroThreshold) {
        how_many_nonzero++;
      }
    }
    LOG(ERROR) << "Minimizing" << i << " with l1 == " << l1max - i * l1delta;

    if (how_many_nonzero >= min_nonzero_coefficients || i == kNumLassoSteps) {
      // Enter the final lasso step
      minimizer.set_convergence_threshold(kConvergenceThreshold);
      minimizer.set_use_simple_convergence_check(kUseSimpleConvergenceCheck);
      i = kNumLassoSteps;
      LOG(ERROR) << "Entered last Run";
    }

    minimizer.Run(kMaxEpochs, kLossEpochs, kConvergenceEpochs,
                  &est_candidate_weights, &loss_history);
    total_epochs_run += minimizer.num_epochs_run();
  }

  // TODO(bazyli) need to decide what to do here because lack of convergence
  // does not mean the solution is necessarily meaningless.
  if (!minimizer.converged()) {
    std::string message =
        "ParallelBoostingWithMomentum did not converge after 10,000 epochs.";
    LOG_STACKDRIVER_COUNT_METRIC(ERROR, kAnalyzeFailure) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }

  if (i != kNumLassoSteps + 1) {
    std::string message = "Lasso did not enter last step before 10,000 epochs.";
    LOG_STACKDRIVER_COUNT_METRIC(ERROR, kAnalyzeFailure) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }

  // We will need to construct the matrix for the second step. This matrix
  // is composed of columns corresponding to identified nonzero candidates
  std::vector<int> second_step_cols;
  second_step_cols.reserve(2 * min_nonzero_coefficients);
  for (int i = 0; i < est_candidate_weights.size(); i++) {
    if (est_candidate_weights[i] > kZeroThreshold) {
      second_step_cols.push_back(i);
    }
  }
  const uint32_t second_step_num_candidates = second_step_cols.size();
  const uint32_t num_bits = config_->num_bits();
  const uint32_t num_cohorts = config_->num_cohorts();
  const uint32_t num_hashes = config_->num_hashes();
  const uint32_t num_observations = bit_counter_.num_observations();
  int nonzero_matrix_entries =
      num_bits * num_cohorts * num_hashes * second_step_num_candidates;

  // We will construct the matrix from triplets which is simple and efficent
  std::vector<Eigen::Triplet<float>> second_step_matrix_triplets;
  second_step_matrix_triplets.reserve(
      nonzero_matrix_entries);  // do we know this exactly?

  // Convert the candidate_matrix_ to colmajor format to iterate over columns
  // efficiently. Question: is it possible and better to have colmajor type
  // everywhere?
  Eigen::SparseMatrix<float, Eigen::ColMajor> candidate_matrix_col_major =
      candidate_matrix_;
  for (uint32_t col_i = 0; col_i < second_step_num_candidates; col_i++) {
    // Iterate over this column and update triplets
    for (Eigen::SparseMatrix<float, Eigen::ColMajor>::InnerIterator it(
             candidate_matrix_col_major, second_step_cols[col_i]);
         it; ++it) {
      second_step_matrix_triplets.push_back(
          Eigen::Triplet<float>(it.row(), col_i, it.value()));
    }
  }

  // Finally build the second step matrix
  Eigen::SparseMatrix<float, Eigen::RowMajor> candidate_submatrix_second_step(
      candidate_matrix_.rows(), second_step_num_candidates);
  candidate_submatrix_second_step.setFromTriplets(
      second_step_matrix_triplets.begin(), second_step_matrix_triplets.end());

  // We can now run the second step solver. We will use parallel boosting with
  // momentum again, with very small l1 and l2 penalties. We could use a
  // standard least squares solver here (e.g. based on QR decomposition).
  // However, we still cannot technically guarantee that the columns are
  // linearly independent, and so a tiny penalty will prevent the coefficients
  // from behaving ''wildly'' (this is a better-safe-than-sorry choice); also,
  // we have a very good initial point from the lasso computations so we expect
  // to converge fast (and the problem is smaller than before); finally, notice
  // that the values from lasso computations are a bit biased (likely lower)
  // because of penalty, so the solution from this step should be closer to the
  // underlying distribution.
  lossmin::Weights est_candidate_weights_second_step =
      lossmin::Weights(second_step_num_candidates);
  for (uint32_t i = 0; i < second_step_cols.size(); i++) {
    int first_step_col_num = second_step_cols[i];
    est_candidate_weights_second_step[i] =
        est_candidate_weights[first_step_col_num];
  }

  const float l1_second_step = 1e-2 * minimizer.l1();
  const float l2_second_step = kL2toL1Ratio * l1_second_step;
  const int num_runs = 10;
  const int max_epochs_single_run = 500;
  // We perform this a number of times to estimate standard deviations
  // and choose statistically significant
  // TODO(bazyli) this is not working properly yet, not sure why
  est_candidate_weights_second_step = GetSignificantNonZeros(
      l1_second_step, l2_second_step, num_runs, max_epochs_single_run,
      kLossEpochs, kConvergenceEpochs, kRelativeConvergenceThreshold,
      kZeroThreshold, alpha, kUseSimpleConvergenceCheck,
      est_candidate_weights_second_step, est_std_errors,
      candidate_submatrix_second_step, as_label_set);

  // Prepare the final solution vector
  results_out->resize(num_candidates);
  for (int i = 0; i < num_candidates; i++) {
    results_out->at(i).count_estimate = 0;
  }

  for (uint32_t i = 0; i < est_candidate_weights_second_step.size(); i++) {
    int first_step_col_num = second_step_cols[i];
    results_out->at(first_step_col_num).count_estimate =
        est_candidate_weights_second_step[i] * num_observations;
  }

  // Save minimizer data afer run (from first step)
  minimizer_data_.num_epochs_run = total_epochs_run;
  minimizer_data_.converged = minimizer.converged();
  if (!loss_history.empty()) {
    minimizer_data_.final_loss = loss_history.back();
  }
  // Save final penalties from lasso computations
  minimizer_data_.l1 = minimizer.l1();
  minimizer_data_.l2 = minimizer.l2();
  minimizer_data_.convergence_threshold = kConvergenceThreshold;

  return grpc::Status::OK;
}

grpc::Status RapporAnalyzer::ExtractEstimatedBitCountRatiosAndStdErrors(
    Eigen::VectorXf* est_bit_count_ratios, std::vector<float>* est_std_errors) {
  VLOG(5) << "RapporAnalyzer::ExtractEstimatedBitCountRatios()";
  CHECK(est_bit_count_ratios);

  if (!config_->valid()) {
    return grpc::Status(grpc::INVALID_ARGUMENT,
                        "Invalid RapporConfig passed to constructor.");
  }

  if (candidate_map_.candidate_list == nullptr ||
      candidate_map_.candidate_list->candidates_size() == 0) {
    return grpc::Status(grpc::INVALID_ARGUMENT,
                        "Cannot perform RAPPOR analysis because no candidate "
                        "list was specified.");
  }

  const uint32_t num_bits = config_->num_bits();
  const uint32_t num_cohorts = config_->num_cohorts();

  est_bit_count_ratios->resize(num_cohorts * num_bits);
  est_std_errors->resize(num_cohorts * num_bits);

  const std::vector<CohortCounts>& estimated_counts =
      bit_counter_.EstimateCounts();
  CHECK(estimated_counts.size() == num_cohorts);

  int cohort_block_base = 0;
  for (auto& cohort_data : estimated_counts) {
    CHECK(cohort_data.count_estimates.size() == num_bits);
    for (size_t bit_index = 0; bit_index < num_bits; bit_index++) {
      // |bit_index| is an index "from the right".
      size_t bloom_index = num_bits - 1 - bit_index;
      (*est_bit_count_ratios)(cohort_block_base + bloom_index) =
          cohort_data.count_estimates[bit_index] /
          static_cast<double>(cohort_data.num_observations);
      (*est_std_errors)[cohort_block_base + bloom_index] =
          cohort_data.std_errors[bit_index] /
          static_cast<double>(cohort_data.num_observations);
    }
    cohort_block_base += num_bits;
  }

  return grpc::Status::OK;
}

grpc::Status RapporAnalyzer::BuildCandidateMap() {
  VLOG(5) << "RapporAnalyzer::BuildCandidateMap()";
  if (!config_->valid()) {
    return grpc::Status(grpc::FAILED_PRECONDITION,
                        "Invalid RapporConfig passed to constructor.");
  }

  if (candidate_map_.candidate_list == nullptr ||
      candidate_map_.candidate_list->candidates_size() == 0) {
    return grpc::Status(grpc::INVALID_ARGUMENT,
                        "Cannot perform RAPPOR analysis because no candidate "
                        "list was specified.");
  }

  // TODO(rudominer) We should cache candidate_matrix_ rather than recomputing
  // candidate_map_ and candidate_matrix_ each time.

  const uint32_t num_bits = config_->num_bits();
  const uint32_t num_cohorts = config_->num_cohorts();
  const uint32_t num_hashes = config_->num_hashes();
  const uint32_t num_candidates =
      candidate_map_.candidate_list->candidates_size();

  if (VLOG_IS_ON(4)) {
    VLOG(4) << "RapporAnalyzer: Start list of " << num_candidates
            << " candidates:";
    for (const std::string& candidate :
         candidate_map_.candidate_list->candidates()) {
      VLOG(4) << "RapporAnalyzer: candidate: " << candidate;
    }
    VLOG(4) << "RapporAnalyzer: End list of " << num_candidates
            << " candidates.";
  }

  candidate_matrix_.resize(num_cohorts * num_bits, num_candidates);
  std::vector<Eigen::Triplet<float>> sparse_matrix_triplets;
  sparse_matrix_triplets.reserve(num_candidates * num_cohorts * num_hashes);

  int column = 0;
  for (const std::string& candidate :
       candidate_map_.candidate_list->candidates()) {
    // In rappor_encoder.cc it is not std::strings that are encoded but rather
    // |ValuePart|s. So here we want to take the candidate as a string and
    // convert it into a serialized |ValuePart|.
    ValuePart candidate_as_value_part;
    candidate_as_value_part.set_string_value(candidate);
    std::string serialized_candidate;
    candidate_as_value_part.SerializeToString(&serialized_candidate);

    // Append a CohortMap for this candidate.
    candidate_map_.candidate_cohort_maps.emplace_back();
    CohortMap& cohort_map = candidate_map_.candidate_cohort_maps.back();

    // Iterate through the cohorts.
    int row_block_base = 0;
    for (size_t cohort = 0; cohort < num_cohorts; cohort++) {
      // Append an instance of |Hashes| for this cohort.
      cohort_map.cohort_hashes.emplace_back();
      Hashes& hashes = cohort_map.cohort_hashes.back();

      // Form one big hashed value of the serialized_candidate. This will be
      // used to obtain multiple bit indices.
      byte hashed_value[crypto::hash::DIGEST_SIZE];
      if (!RapporEncoder::HashValueAndCohort(serialized_candidate, cohort,
                                             num_hashes, hashed_value)) {
        return grpc::Status(grpc::INTERNAL,
                            "Hash operation failed unexpectedly.");
      }

      // bloom_filter is indexed "from the left". That is bloom_filter[0]
      // corresponds to the most significant bit of the first byte of the
      // Bloom filter.
      std::vector<bool> bloom_filter(num_bits, false);

      // Extract one bit index for each of the hashes in the Bloom filter.
      for (size_t hash_index = 0; hash_index < num_hashes; hash_index++) {
        uint32_t bit_index =
            RapporEncoder::ExtractBitIndex(hashed_value, hash_index, num_bits);
        hashes.bit_indices.push_back(bit_index);
        // |bit_index| is an index "from the right".
        bloom_filter[num_bits - 1 - bit_index] = true;
      }

      // Add triplets to the sparse matrix representation. For the current
      // column and the current block of rows we add a 1 into the row
      // corresponding to the index of each set bit in the Bloom filter.
      for (size_t bloom_index = 0; bloom_index < num_bits; bloom_index++) {
        if (bloom_filter[bloom_index]) {
          int row = row_block_base + bloom_index;
          sparse_matrix_triplets.emplace_back(row, column, 1.0);
        }
      }

      // In our sparse matrix representation each cohort corresponds to a block
      // of |num_bits| rows.
      row_block_base += num_bits;
    }
    // In our sparse matrix representation a column corresponds to a candidate.
    column++;
    row_block_base = 0;
  }

  candidate_matrix_.setFromTriplets(sparse_matrix_triplets.begin(),
                                    sparse_matrix_triplets.end());

  return grpc::Status::OK;
}

// Run the second step of Analyzer num_runs times and return solution
// with only significant nonzero coefficients
lossmin::Weights RapporAnalyzer::GetSignificantNonZeros(
    const float l1, const float l2, const int num_runs, const int max_epochs,
    const int loss_epochs, const int convergence_epochs,
    const float relative_convergence_threshold, const float zero_threshold,
    const float alpha, const bool use_simple_convergence,
    const lossmin::Weights& est_candidate_weights,
    const std::vector<float>& est_standard_errs,
    const lossmin::InstanceSet& instances,
    const Eigen::VectorXf& as_label_set) {
  const int num_candidates = est_candidate_weights.size();
  const int num_labels = as_label_set.size();
  std::vector<lossmin::Weights> est_weights_runs;
  lossmin::Weights mean_est_weights = lossmin::Weights::Zero(num_candidates);

  lossmin::LinearRegressionLossFunction loss_function;
  for (int i = 0; i < num_runs; i++) {
    lossmin::VectorXf new_label_set(num_labels);
    lossmin::Weights new_candidate_weights = est_candidate_weights;

    for (int j = 0; j < num_labels; j++) {
      std::normal_distribution<float> nrm_distr(0, est_standard_errs[j]);
      float noise = nrm_distr(random_dev_);
      new_label_set(j) = as_label_set(j) + noise;
    }

    std::vector<float> loss_history_not_used;
    lossmin::GradientEvaluator grad_eval(instances, new_label_set,
                                         &loss_function);
    lossmin::ParallelBoostingWithMomentum minimizer(l1, l2, grad_eval);

    lossmin::Weights initial_gradient = lossmin::Weights(num_candidates);
    minimizer.SparseInnerProductGradient(new_candidate_weights,
                                         &initial_gradient);
    float initial_mean_gradient_norm = initial_gradient.norm() / num_candidates;
    float convergence_threshold = std::max(
        1e-12f, relative_convergence_threshold * initial_mean_gradient_norm);

    minimizer.set_phi_center(new_candidate_weights);
    minimizer.set_convergence_threshold(convergence_threshold);
    minimizer.set_zero_threshold(zero_threshold);
    minimizer.set_use_simple_convergence_check(use_simple_convergence);
    minimizer.set_alpha(alpha);
    minimizer.set_beta(1 - alpha);
    minimizer.Run(max_epochs, loss_epochs, convergence_epochs,
                  &new_candidate_weights, &loss_history_not_used);
    mean_est_weights += new_candidate_weights / num_runs;
    est_weights_runs.push_back(new_candidate_weights);
  }

  // Compute the sample means and standard deviations
  lossmin::Weights sample_stds = lossmin::Weights::Zero(num_candidates);
  for (auto& est_weight : est_weights_runs) {
    sample_stds += (est_weight - mean_est_weights).array().pow(2).matrix();
  }
  sample_stds = sample_stds / (num_runs - 1);
  sample_stds = sample_stds.array().sqrt();
  // Determine a coefficient significant if above zero threshold + 2 standard
  // deviations
  mean_est_weights = mean_est_weights.array();
  lossmin::Weights upper_bound = 2 * sample_stds;// + zero_threshold);
  upper_bound = upper_bound.array() + zero_threshold;

  lossmin::Weights significant_est_weights =
      (mean_est_weights.array() >= upper_bound.array())
          .select(mean_est_weights, 0).matrix();

  return significant_est_weights;
}

}  // namespace rappor
}  // namespace cobalt

/*

Justification for the formula used in ExtractEstimatedBitCountRatios
-------------------------------------------------------------------
See the comments at the declaration of the method
ExtractEstimatedBitCountRatios() in rappor_analyzer.h for the context and
the definitions of the symbols used here.

Here we justify the use of the formula

     est_bit_count_ratios[i*k +j] = est_count_i_j / n_i.

Let A be the binary sparse matrix produced by the method BuildCandidateMap()
and stored in candidate_matrix_. Let b be the column vector produced by
the method ExtractEstimatedBitCountRatios() and stored in the variable
est_bit_count_ratios.  In RapporAnalyzer::Analyze() we compute an estimate
of a solution to the equation Ax = b. The question we want to address here
is how do we know we are using the correct value of b? In particular, why is it
appropriate to divide each entry by n_i, the number of observations from
cohort i?

The assumption that underlies the justifcation is that the probability of
a given candidate string occurring is the same in each cohort. That is, there
is a probability distribution vector x_0 of length s = # of candidates such
that for each cohort i < m, and each candidate index r < s,
x_0[r] =
   (number of true observations of candidate r in cohort i) /
        (number of observations from cohort i)

Assume such an x_0 exists. Now let n_i = (number of observations from cohort i).
Then consider the vector b_i = A (n_i) x_0. We are only concerned with the
entries in b_i corresponding to cohort i, that is the entries
i*k + j for 0 <= j < k. Fix such a j and note that
b_i[i*k + j] = "the true count of 1's for bit j in cohort i". That is, the
count of 1's for bit j in cohort i prior to flipping bits for randomized
response. In other words, the count of 1's if we use p = 0, q = 1.

Dividing both sides of the equation A (n_i) x_0 = b_i by n_i and focusing
only on cohort i we get
     A x_0 [i*k + j] = "the true count of 1's for bit j in cohort i" / n_i

Let b* = A x_0. Then we have:

(i) x_0 is a solution to the equation Ax = b*
(ii) b*[i*k + j] = "the true count of 1's for bit j in cohort i" / n_i

This justifies our use of the vector b. We have
 b[i*k + j] = "the estimated count of 1's for bit j in cohort i" / n_i

 and we seek an estimate to an x such that Ax = b. Such an x may therefore
 naturally be considered to be an estimate of x_0.

*/
