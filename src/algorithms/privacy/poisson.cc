#include "src/algorithms/privacy/poisson.h"

#include <cmath>
#include <limits>

#include "src/algorithms/random/distributions.h"

namespace cobalt {

std::vector<uint64_t> ApplyPoissonNoise(const std::vector<uint64_t>& indices, uint64_t max_index,
                                       PoissonParameter lambda, SecureBitGeneratorInterface<uint32_t>* gen) {
  // Loss of precision can result in rounding values down. To avoid this, we do the arithmetic using long double.
  static_assert(std::numeric_limits<long double>::digits >= std::numeric_limits<uint64_t>::digits);
  long double max_index_plus_1 = static_cast<long double>(max_index) + 1;
  long double long_double_lambda = static_cast<long double>(lambda.get());
  double lambda_times_num_index = static_cast<double>(max_index_plus_1 * long_double_lambda);
  // Casting from long double can round down. If rounding down is detected, we purposefully round up.
  if (static_cast<long double>(lambda_times_num_index) < (max_index_plus_1 * long_double_lambda)) {
    lambda_times_num_index = std::nexttoward(lambda_times_num_index, lambda_times_num_index + 1);
  }
  PoissonDistribution poisson(gen, PoissonParameter(lambda_times_num_index));
  DiscreteUniformDistribution uniform(gen, 0, max_index);

  std::vector<uint64_t> with_noise(indices.begin(), indices.end());

  uint32_t added_ones = poisson.Sample();
  for (uint32_t i = 0; i < added_ones; i++) {
    with_noise.push_back(uniform.Sample());
  }

  return with_noise;
}

double DebiasPoissonCount(uint64_t raw_count, uint64_t num_contributions, PoissonParameter lambda) {
  return (static_cast<double>(raw_count) - lambda.get() * static_cast<double>(num_contributions));
}

}  // namespace cobalt
