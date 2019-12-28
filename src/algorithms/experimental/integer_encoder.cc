#include "src/algorithms/experimental/integer_encoder.h"

#include "src/registry/buckets_config.h"

namespace cobalt {

using config::IntegerBucketConfig;

IntegerEncoder::IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, const IntegerBuckets& buckets,
                               double p) {
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  randomizer_.reset(new ResponseRandomizer(gen, bucket_config_->OverflowBucket(), p));
}

IntegerEncoder::IntegerEncoder(BitGeneratorInterface<uint32_t>* gen, int64_t min_int,
                               int64_t max_int, uint32_t partitions, double p) {
  int64_t step_size = (max_int - min_int) / partitions;
  IntegerBuckets buckets;
  auto linear_buckets = buckets.mutable_linear();
  linear_buckets->set_floor(min_int);
  linear_buckets->set_num_buckets(partitions);
  linear_buckets->set_step_size(step_size);
  bucket_config_ = IntegerBucketConfig::CreateFromProto(buckets);
  randomizer_.reset(new ResponseRandomizer(gen, bucket_config_->OverflowBucket(), p));
}

uint32_t IntegerEncoder::Encode(int64_t val) {
  uint32_t true_index = bucket_config_->BucketIndex(val);
  return randomizer_->Encode(true_index);
}

}  // namespace cobalt
