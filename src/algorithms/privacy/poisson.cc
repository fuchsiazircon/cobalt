#include "src/algorithms/privacy/poisson.h"

#include "src/algorithms/random/distributions.h"

namespace cobalt {

std::vector<uint64_t> ApplyPoissonNoise(const std::vector<uint64_t>& indices, uint64_t max_index,
                                       PoissonParameter lambda, SecureBitGeneratorInterface<uint32_t>* gen) {
  std::vector<uint64_t> with_noise(indices.begin(), indices.end());
  Probability p_non_zero(1-std::exp(-lambda.get()));
  GeometricDistribution  dist(gen, p_non_zero);
  ZeroTruncatedPoissonDistribution added_ones_dist(gen, lambda);

  for (uint64_t index = dist.Sample(); index <= max_index; index += dist.Sample() + 1) {
    int added_ones = added_ones_dist.Sample();
    for (int i = 0; i < added_ones; i++) {
      with_noise.push_back(index);
    }
  }

  return with_noise;
}

double DebiasPoissonCount(uint64_t raw_count, uint64_t num_contributions, PoissonParameter lambda) {
  return (static_cast<double>(raw_count) - lambda.get() * static_cast<double>(num_contributions));
}

}  // namespace cobalt
