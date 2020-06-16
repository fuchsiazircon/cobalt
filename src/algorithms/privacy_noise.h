#ifndef COBALT_SRC_ALGORITHMS_PRIVACY_NOISE_H_
#define COBALT_SRC_ALGORITHMS_PRIVACY_NOISE_H_

#include <random>
#include <vector>

#include "src/algorithms/experimental/random.h"

namespace cobalt {

std::vector<uint64_t> ApplyRapporNoise(const std::vector<uint64_t>& indices,
                                       uint64_t max_index, double p,
                                       BitGeneratorInterface<uint32_t>* gen);

}  // namespace cobalt

#endif  // COBALT_SRC_ALGORITHMS_PRIVACY_NOISE_H_
