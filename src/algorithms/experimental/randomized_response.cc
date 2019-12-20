#include "src/algorithms/experimental/randomized_response.h"

#include <algorithm>

namespace cobalt {

ResponseRandomizer::ResponseRandomizer(BitGeneratorInterface<uint32_t>* gen, uint32_t max_index,
                                       double p)
    : max_index_(max_index) {
  bernoulli_dist_ = BernoulliDistribution(gen, p);
  uniform_dist_ = DiscreteUniformDistribution(gen, 0u, max_index);
}

uint32_t ResponseRandomizer::Encode(uint32_t index) {
  uint32_t true_result = std::min(max_index_, index);
  uint32_t random_result = uniform_dist_.Sample();
  if (bernoulli_dist_.Sample()) {
    return random_result;
  } else {
    return true_result;
  }
}

}  // namespace cobalt
