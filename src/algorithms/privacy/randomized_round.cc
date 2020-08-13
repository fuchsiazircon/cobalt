#include "src/algorithms/privacy/randomized_round.h"

#include "src/algorithms/random/distributions.h"

namespace cobalt {

uint64_t DoubleToIndex(double value, double min_value, double max_value, uint64_t num_index_points,
                       BitGeneratorInterface<uint32_t>* gen) {
  double interval_size = (max_value - min_value) / static_cast<double>(num_index_points - 1);
  double approx_index = (value - min_value) / interval_size;
  double lower_index = std::floor(approx_index);
  double distance_to_index = approx_index - lower_index;

  BernoulliDistribution dist(gen, distance_to_index);
  if (dist.Sample()) {
    return static_cast<uint64_t>(lower_index) + 1;
  }

  return static_cast<uint64_t>(lower_index);
}

uint64_t IntegerToIndex(int64_t value, int64_t min_value, int64_t max_value,
                        uint64_t num_index_points, BitGeneratorInterface<uint32_t>* gen) {
  return DoubleToIndex(static_cast<double>(value), static_cast<double>(min_value),
                       static_cast<double>(max_value), num_index_points, gen);
}

double DoubleFromIndex(uint64_t index, double min_value, double max_value,
                       uint64_t num_index_points) {
  double interval_size = (max_value - min_value) / static_cast<double>(num_index_points - 1);
  return min_value + (interval_size * static_cast<double>(index));
}

int64_t IntegerFromIndex(uint64_t index, int64_t min_value, int64_t max_value,
                         uint64_t num_index_points) {
  return static_cast<int64_t>(DoubleFromIndex(index, static_cast<double>(min_value),
                                              static_cast<double>(max_value), num_index_points));
}

}  // namespace cobalt
