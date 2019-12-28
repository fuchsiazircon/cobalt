#include "src/algorithms/experimental/integer_encoder.h"

#include "src/algorithms/experimental/distributions.h"
#include "src/algorithms/experimental/random.h"
#include "src/algorithms/experimental/randomized_response.h"
#include "src/registry/buckets_config.h"

namespace cobalt {

using config::IntegerBucketConfig;

namespace {

IntegerBuckets MakeIntegerBuckets(int64_t min_int, uint32_t num_buckets, uint32_t step_size) {
  IntegerBuckets buckets;
  auto linear_buckets = buckets.mutable_linear();
  linear_buckets->set_floor(min_int);
  linear_buckets->set_num_buckets(num_buckets);
  linear_buckets->set_step_size(step_size);
  return buckets;
}

}  // namespace

IntegerEncoder::IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, const IntegerBuckets& buckets,
                               double p)
    : gen_(gen) {
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  randomizer_.reset(new ResponseRandomizer(gen, bucket_config_->OverflowBucket(), p));
}

IntegerEncoder::IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, int64_t min_int,
                               int64_t max_int, uint32_t partitions, double p)
    : gen_(gen) {
  int64_t step_size = (max_int - min_int) / partitions;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  randomizer_.reset(new ResponseRandomizer(gen, bucket_config_->OverflowBucket(), p));
}

uint32_t IntegerEncoder::Encode(int64_t val, bool random_round) {
  uint32_t bucket_index = bucket_config_->BucketIndex(val);
  if (random_round) {
    bucket_index = RandomRound(val, bucket_index);
  }
  return randomizer_->Encode(bucket_index);
}

uint32_t IntegerEncoder::RandomRound(int64_t val, uint32_t bucket_index) {
  if (bucket_index == bucket_config_->UnderflowBucket() ||
      bucket_index == bucket_config_->OverflowBucket()) {
    return bucket_index;
  }
  int64_t lower_bound = bucket_config_->BucketFloor(bucket_index);
  int64_t width = bucket_config_->BucketFloor(bucket_index + 1) - lower_bound;
  double pos = (double)(val - lower_bound) / (double)width;
  return bucket_index += BernoulliDistribution(gen_, pos).Sample();
}

IntegerSumEstimator::IntegerSumEstimator(const IntegerBuckets& buckets, double p) : p_(p) {
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  frequency_estimator_.reset(new FrequencyEstimator(bucket_config_->OverflowBucket()));
  GetBucketMultipliers(&multipliers_);
}

IntegerSumEstimator::IntegerSumEstimator(int64_t min_int, int64_t max_int, uint32_t partitions,
                                         double p)
    : p_(p) {
  int64_t step_size = (max_int - min_int) / partitions;
  auto buckets = MakeIntegerBuckets(min_int, partitions, step_size);
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  frequency_estimator_.reset(new FrequencyEstimator(bucket_config_->OverflowBucket()));
  GetBucketMultipliers(&multipliers_);
}

std::pair<double, double> IntegerSumEstimator::ComputeSum(
    const std::vector<uint32_t>& encoded_vals) {
  std::vector<uint64_t> frequencies = frequency_estimator_->GetFrequencies(encoded_vals);
  double total = 0.0;
  for (uint32_t index = 0; index < frequencies.size(); index++) {
    total += frequencies[index] * multipliers_[index];
  }
  return std::make_pair(Debias(total, encoded_vals.size()), StdErr(encoded_vals.size(), total));
}

void IntegerSumEstimator::GetBucketMultipliers(std::vector<double>* multipliers) {
  uint32_t underflow_index = bucket_config_->UnderflowBucket();
  uint32_t overflow_index = bucket_config_->OverflowBucket();

  multipliers->resize(overflow_index + 1);
  (*multipliers)[underflow_index] = 0;
  (*multipliers)[overflow_index] = 0;

  for (uint32_t index = underflow_index + 1; index < overflow_index; index++) {
    (*multipliers)[index] = bucket_config_->BucketFloor(index);
  }
}

double IntegerSumEstimator::Debias(int64_t total, uint64_t input_size) {
  return ((double)total - (p_ * input_size) / 2.0) / (1.0 - p_);
}

double IntegerSumEstimator::StdErr(uint64_t input_size, int64_t total) {
  return total * input_size * p_;
}

}  // namespace cobalt
