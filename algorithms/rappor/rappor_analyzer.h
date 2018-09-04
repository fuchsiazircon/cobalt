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

#ifndef COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_H_
#define COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_H_

#include <memory>
#include <random>
#include <string>
#include <vector>

#include "./observation.pb.h"
#include "algorithms/rappor/bloom_bit_counter.h"
#include "algorithms/rappor/rappor_config_validator.h"
#include "config/encodings.pb.h"
#include "config/report_configs.pb.h"
#include "grpc++/grpc++.h"
#include "third_party/eigen/Eigen/SparseCore"
#include "third_party/lossmin/lossmin/eigen-types.h"
#include "third_party/lossmin/lossmin/minimizers/parallel-boosting-with-momentum.h"

namespace cobalt {
namespace rappor {

// A string RAPPOR analysis result for a single candidate. The method
// RapporAnalyzer::Analyze() populates a vector of CandidateResults, one for
// each candidate.
struct CandidateResult {
  double count_estimate;

  double std_error;
};

// A RapporAnalyzer is constructed for the purpose of performing a single
// string RAPPOR analysis.
//
// (1) Construct a RapporAnalyzer passing in a RapporConfig and a
// RapporCandidateList.
//
// (2) Repeatedly invoke AddObservation() to add the set of observations to
//     be analyzed. The observations must all be for the same metric part and
//     must have been encoded using the same encoding configuration. More
//     precisely this means they must be associated with the same customer_id,
//     project_id, metric_id, encoding_config_id and metric_part_name.
//
// (3) Invoke Analyze() to perform the string RAPPOR analysis and obtain the
//     results.
//
// (4) Optionally examine the underlying BloomBitCounter via the bit_counter()
//     accessor.
class RapporAnalyzer {
 public:
  // Constructs a RapporAnalyzer for the given config and candidates. All of the
  // observations added via AddObservation() must have been encoded using this
  // config. If the config is not valid then all calls to AddObservation()
  // will return false.
  // Does not take ownership of |candidates|.
  //
  // If |candidates| is NULL or empty then AddObservation() may still succeed
  // but Analyze() will return INVALID_ARGUMENT.
  //
  // TODO(rudominer) Enhance this API to also accept DP release parameters.
  explicit RapporAnalyzer(const RapporConfig& config,
                          const RapporCandidateList* candidates);

  // Adds an additional observation to be analyzed. The observation must have
  // been encoded using the RapporConfig passed to the constructor.
  //
  // Returns true to indicate the observation was added without error.
  bool AddObservation(const RapporObservation& obs);

  // Performs the string RAPPOR analysis and writes the results to
  // |results_out|. Return OK for success or an error status.
  //
  // |results_out| will initially be cleared and, upon success of the alogrithm,
  // will contain a vector of size candidates->size() where |candidates| is the
  // argument to the constructor. |results_out| will be in the same order
  // as |candidates|. More precisely, the CandidateResult in
  // (*results_out)[i] will be the result for the candidate in (*candidates)[i].
  grpc::Status Analyze(std::vector<CandidateResult>* results_out);

  // Gives access to the underlying BloomBitCounter.
  const BloomBitCounter& bit_counter() { return bit_counter_; }

 private:
  friend class RapporAnalyzerTest;

  // Builds the RAPPOR CandidateMap and the associated sparse matrix based on
  // the data passed to the constructor.
  grpc::Status BuildCandidateMap();

  // An instance of Hashes is implicitly associated with a given
  // (candidate, cohort) pair and gives the list of hash values for that pair
  // under each of several hash functions. Each of the hash values is a
  // bit index in a Bloom filter.
  struct Hashes {
    // This vector has size h = num_hashes from the RapporConfig passed
    // to the RapporAnalyzer constructor. bit_indices[i] contains the value of
    // the ith hash function applied to the implicitly associated
    // (candidate, cohort) pair. bit_indices[i] is a bit index in the range
    // [0, k) where k = num_bloom_bits from the RapporConfig passed to the
    // RapporAnalyzer constructor.
    //
    // IMPORTANT: We index bits "from the right." This means that bit number
    // zero is the least significant bit of the last byte of the Bloom filter.
    std::vector<uint16_t> bit_indices;
  };

  // An instance of CohortMap is implicitly associated with a given
  // candidate string S and gives the Hashes for the pairs (S, cohort)
  // for each cohort in the range [0, num_cohorts).
  struct CohortMap {
    // This vector has size m = num_cohorts from the RapporConfig passed to
    // the RapporAnalyzer constructor. cohort_hashes[i] contains the Hashes
    // for cohort i.
    std::vector<Hashes> cohort_hashes;
  };

  // CandidateMap stores the list of all candidates and a parallel list of
  // CohortMaps for each candidate.
  struct CandidateMap {
    // Contains the list of all candidates. (pointer not owned)
    const RapporCandidateList* candidate_list;

    // This vector has size equal to the number of candidates in
    // |candidate_list|. candidate_cohort_maps[i] contains the CohortMap for
    // the ith candidate.
    std::vector<CohortMap> candidate_cohort_maps;
  };

  // MinimizerData stores the data from the lossmin minimizer after run
  struct MinimizerData {
    bool converged;

    bool reached_solution;

    bool reached_last_lasso_subproblem;

    int num_epochs_run;

    double final_loss;

    double l1;

    double l2;

    double convergence_threshold;
  };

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
  // function returns with the number of nonzero coefficients of the solution
  // (i.e. the zero norm of the solution). The solution itdelf is written at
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
  int RunFirstRapporStep(const int max_nonzero_coeffs,
                         const double max_solution_1_norm,
                         const lossmin::LabelSet& as_label_set,
                         lossmin::Weights* est_candidate_weights);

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
  // algorithm with |est_candidate_weights| as the initial guess. The parameters
  // |max_epochs|, |loss_epochs|, |zero_threshold| are used as parameters in the
  // minimizer. Their use is analogous to the one in the first step of Analyze.
  // Note(bazyli) Conceptually, l1 and l2 are negligibly small.
  // TODO(bazyli) We can try to use QR in the same way instead or think if
  // (pseudo?) inversion is an option.
  void GetExactValuesAndStdErrs(const double l1,
                                const lossmin::Weights& est_candidate_weights,
                                const std::vector<double>& est_standard_errs,
                                const lossmin::InstanceSet& instances,
                                const lossmin::LabelSet& as_label_set,
                                lossmin::Weights* exact_est_candidate_weights,
                                lossmin::Weights* est_candidate_errors);
  // Computes the column vector est_bit_count_ratios as well as a vector
  // est_std_errors of the corresponding standard errors. This method should be
  // invoked after all Observations have been added via AddObservation().
  //
  // est_bit_count_ratios is a column vector of length m * k where
  // m = # of cohorts
  // k = # of Bloom filter bits per cohort.
  //
  // For i < m, j < k, est_bit_count_ratios[i*k +j] = est_count_i_j / n_i
  // where
  // est_count_i_j = the estimate of the true number of times that bit j was
  //                 set in cohort i.
  // n_i           = the number of observations from cohort i
  //
  // Likewise, est_std_errors[i*k + j] = std_error_i_j / n_i
  // where
  // std_error_i_j = the unbiased sample estimate of the standard deviation of
  // est_count_i_j, and n_i is the same as above.
  //
  // These values are extracted from the BloomBitCounter.
  //
  // See the note at the bottom of rappor_anlayzer.cc for a justification of
  // the formulas.
  grpc::Status ExtractEstimatedBitCountRatiosAndStdErrors(
      Eigen::VectorXd* est_bit_count_ratios,
      std::vector<double>* est_std_errors);

  BloomBitCounter bit_counter_;

  std::shared_ptr<RapporConfigValidator> config_;

  CandidateMap candidate_map_;

  // candidate_matrix_ is a representation of candidate_map_ as a sparse matrix.
  // It is an (m * k) X s sparse binary matrix, where
  // m = # of cohorts
  // k = # of Bloom filter bits per cohort
  // s = # of candidates
  // and for i < m, j < k, r < s candidate_matrix_[i*k + j, r] = 1 iff
  // candidate_map_.candidate_cohort_maps[r].cohort_hashes[i].bit_indices[g] =
  //     k - j
  // for at least one g < h where h = # of hashes.
  //
  // In other words, if one of the hash functions for cohort i hashes candidate
  // r to bit j (indexed from the left) then we put a 1 in column r, row
  // i*k + j.
  //
  // The expression (k - j) above is due to the fact that
  // candidate_map_ indexes bits from the right instead of from the left.
  Eigen::SparseMatrix<double, Eigen::RowMajor> candidate_matrix_;

  MinimizerData minimizer_data_;

  // Random device (used for generating Gaussian noise in
  // GetSignificantNonZeros)
  std::random_device random_dev_;
};

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_RAPPOR_ANALYZER_H_
