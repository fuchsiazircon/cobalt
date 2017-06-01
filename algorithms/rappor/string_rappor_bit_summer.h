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

#ifndef COBALT_ALGORITHMS_RAPPOR_STRING_RAPPOR_BIT_SUMMER_H_
#define COBALT_ALGORITHMS_RAPPOR_STRING_RAPPOR_BIT_SUMMER_H_

namespace cobalt {
namespace rappor {

class StringRapporBitSummer {
 public:
  // Stores the accumulated bit sums and the adjusted count estimates
  // for a single cohort.
  struct CohortCounts {
    CohortCounts(uint32_t cohort_num, size_t num_bits)
        : cohort_num(cohort_num), num_bits(num_bits), bit_sums(num_bits, 0) {}

    // Which cohort is this?
    uint32_t cohort_num;

    // The number of bit positions in which we will accumulate counts.
    uint32_t num_bits;

    // The number of observations for this cohort. Each observation will add
    // one to one or more position in |bit_sums|.
    size_t num_observations = 0;

    // Used by the enclosing code to store the number of times an invalid
    // observation was seen for this cohort.
    size_t observation_errors = 0;

    // The following three vectors are either empty, to indicate that they
    // have not yet been computed, or else they have size |num_bits|.

    // The raw counts for each bit position.
    std::vector<size_t> bit_sums;

    // The adjusted counts giving our estimate of the true pre-encoded count.
    std::vector<double> count_estimates;

    // The standard error corresponding to our count estimate.
    std::vector<double> std_error;
  };

 private:
  std::unique_ptr<RapporConfigValidator> config_;

  // A vector of length |config_->num_cohorts|.
  std::vector<CohortCounts> estimated_bloom_counts_;
};

}  // namespace rappor
}  // namespace cobalt

#endif  // COBALT_ALGORITHMS_RAPPOR_STRING_RAPPOR_BIT_SUMMER_H_
