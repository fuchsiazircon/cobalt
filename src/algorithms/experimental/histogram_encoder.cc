#include "src/algorithms/experimental/histogram_encoder.h"

#include "src/algorithms/experimental/integer_encoder.h"
#include "src/algorithms/experimental/random.h"

namespace cobalt {

HistogramEncoder::HistogramEncoder(BitGeneratorInterface<uint32_t>* gen, uint32_t max_index,
                                   int64_t max_count, uint32_t partitions, double p)
    : max_index_(max_index) {
  integer_encoder_.reset(new IntegerEncoder(gen, 0, max_count, partitions, p));
}

std::vector<uint32_t> HistogramEncoder::Encode(const std::vector<int64_t>& histogram,
                                               bool random_round) {
  std::vector<uint32_t> encoded(max_index_ + 1);
  for (uint32_t index = 0; index <= max_index_; index++) {
    encoded[index] = integer_encoder_->Encode(histogram[index], random_round);
  }
  return encoded;
}

HistogramSumEstimator::HistogramSumEstimator(uint32_t max_index, int64_t max_count,
                                             uint32_t partitions, double p)
    : max_index_(max_index) {
  integer_sum_estimator_.reset(new IntegerSumEstimator(0, max_count, partitions, p));
}

std::vector<std::pair<double, double>> HistogramSumEstimator::ComputeSum(
    const std::vector<std::vector<uint32_t>>& encoded_histograms) {
  std::vector<std::pair<double, double>> decoded(max_index_ + 1);
  for (uint32_t index = 0; index <= max_index_; index++) {
    std::vector<uint32_t> encoded_bucket_counts;
    for (const std::vector<uint32_t>& histogram : encoded_histograms) {
      encoded_bucket_counts.push_back(histogram[index]);
    }
    decoded[index] = integer_sum_estimator_->ComputeSum(encoded_bucket_counts);
  }
  return decoded;
}

}  // namespace cobalt
