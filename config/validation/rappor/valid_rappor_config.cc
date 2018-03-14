// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <sstream>
#include <utility>

#include "config/validation/rappor/valid_rappor_config.h"
#include "grpc++/grpc++.h"
#include "third_party/tensorflow_statusor/status_macros.h"
#include "util/crypto_util/hash.h"

namespace cobalt {
namespace config {
namespace validation {
namespace rappor {

using crypto::hash::DIGEST_SIZE;
using grpc::StatusCode;

namespace {

// Factors out some common validation logic.
grpc::Status CommonValidate(float prob_0_becomes_1, float prob_1_stays_1,
                            float prob_rr) {
  if (prob_0_becomes_1 < 0.0 || prob_0_becomes_1 > 1.0) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "prob_0_becomes_1 is not in range [0.0, 1.0]");
  }
  if (prob_1_stays_1 < 0.0 || prob_1_stays_1 > 1.0) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "prob_1_stays_1 is not in range [0.0, 1.0]");
  }
  if (prob_0_becomes_1 == prob_1_stays_1) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "prob_0_becomes_1 == prob_1_stays_1");
  }
  if (prob_0_becomes_1 > prob_1_stays_1) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "prob_0_becomes_1 > prob_1_stays_1");
  }
  if (prob_rr != 0.0) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT, "prob_rr not supported");
  }

  return grpc::Status::OK;
}

}  // namespace

// Constructor for String RAPPOR
StatusOr<std::unique_ptr<ValidRapporConfig>>
ValidRapporConfig::GetValidRapporConfig(const RapporConfig &config) {
  std::unique_ptr<ValidRapporConfig> cfg(new ValidRapporConfig(config));
  auto status(CommonValidate(cfg->prob_0_becomes_1_, cfg->prob_1_stays_1_,
                             config.prob_rr()));
  if (!status.ok()) {
    return std::move(status);
  }

  if (cfg->num_bits_ <= 1 || cfg->num_bits_ > 1024) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "for k = num_bits we require 1 < k <= 1024");
  }
  if ((cfg->num_bits_ & (cfg->num_bits_ - 1)) != 0) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "k = num_bits must be a power of 2.");
  }
  if (cfg->num_hashes_ < 1 || cfg->num_hashes_ > 8 ||
      cfg->num_hashes_ >= cfg->num_bits_) {
    return grpc::Status(
        StatusCode::INVALID_ARGUMENT,
        "For k = num_bits and h = num_hashes we require  1 <= h "
        "<= 8 and h < k.");
  }
  // We consume 2 bytes of the digest per hash.
  if (cfg->num_hashes_ * 2 > DIGEST_SIZE) {
    // This should not happen unless DIGEST_SIZE is changed to a value that is
    // too small.
    return grpc::Status(
        StatusCode::INVALID_ARGUMENT,
        "DIGEST_SIZE too small for number of hashes: " + DIGEST_SIZE);
  }
  if (cfg->num_cohorts_ < 1 || cfg->num_cohorts_ > 1024) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "For m = num_cohorts we require 1 <= m <= 1024.");
  }
  cfg->num_cohorts_2_power_ = MinPower2Above((uint16_t(cfg->num_cohorts_)));
  if (cfg->num_cohorts_2_power_ <= 0u || cfg->num_cohorts_2_power_ > 1024u) {
    return grpc::Status(StatusCode::INVALID_ARGUMENT,
                        "for m = num_cohorts_2_power we require 0 < m <= 1024");
  }

  return cfg;
}

ValidRapporConfig::ValidRapporConfig(const RapporConfig &config)
    : prob_0_becomes_1_(config.prob_0_becomes_1()),
      prob_1_stays_1_(config.prob_1_stays_1()),
      num_bits_(config.num_bloom_bits()),
      num_hashes_(config.num_hashes()),
      num_cohorts_(config.num_cohorts()) {}

// Constructor for Basic RAPPOR
StatusOr<std::unique_ptr<ValidRapporConfig>>
ValidRapporConfig::GetValidRapporConfig(const BasicRapporConfig &config) {
  std::unique_ptr<ValidRapporConfig> cfg(
      new ValidRapporConfig(std::move(config)));
  auto status(CommonValidate(cfg->prob_0_becomes_1_, cfg->prob_1_stays_1_,
                             config.prob_rr()));
  if (!status.ok()) {
    return status;
  }

  status = cfg->ExtractCategories(config);
  if (!status.ok()) {
    return status;
  }

  cfg->num_bits_ = cfg->categories_.size();

  // Insert all of the categories into the map.
  size_t index = 0;
  for (const auto &category : cfg->categories_) {
    std::string serialized_value_part;
    category.SerializeToString(&serialized_value_part);
    auto result =
        cfg->category_to_bit_index_.emplace(serialized_value_part, index++);
    if (!result.second) {
      return grpc::Status(StatusCode::INVALID_ARGUMENT,
                          "category missing second part");
    }
  }

  return cfg;
}

// Extracts the categories from |config| and populates |*categories|.  We
// support string and integer categories and we use ValueParts to represent
// these two uniformly. Returns true if |config| is valid or  false otherwise.
grpc::Status ValidRapporConfig::ExtractCategories(
    const BasicRapporConfig &config) {
  switch (config.categories_case()) {
    case BasicRapporConfig::kStringCategories: {
      size_t num_categories_ = config.string_categories().category_size();
      if (num_categories_ <= 1 || num_categories_ >= 1024) {
        return grpc::Status(StatusCode::INVALID_ARGUMENT,
                            "for k = num_categories we require 1 < k < 1024");
      }
      for (auto category : config.string_categories().category()) {
        if (category.empty()) {
          return grpc::Status(StatusCode::INVALID_ARGUMENT,
                              "found an empty category");
        } else {
          ValuePart value_part;
          value_part.set_string_value(category);
          categories_.push_back(value_part);
        }
      }
    } break;
    case BasicRapporConfig::kIntRangeCategories: {
      int64_t first = config.int_range_categories().first();
      int64_t last = config.int_range_categories().last();
      int64_t num_categories_ = last - first + 1;
      if (last <= first || num_categories_ >= 1024) {
        return grpc::Status(StatusCode::INVALID_ARGUMENT,
                            "categories fell outside of the range [1, 1024]");
      }
      for (int64_t category = first; category <= last; category++) {
        ValuePart value_part;
        value_part.set_int_value(category);
        categories_.push_back(value_part);
      }
    } break;
    case BasicRapporConfig::kIndexedCategories: {
      uint32_t num_categories_ = config.indexed_categories().num_categories();
      if (num_categories_ >= 1024) {
        return grpc::Status(StatusCode::INVALID_ARGUMENT,
                            "too many categories (>= 1024)");
      }
      for (uint32_t i = 0; i < num_categories_; i++) {
        ValuePart value_part;
        value_part.set_index_value(i);
        categories_.push_back(value_part);
      }
    } break;
    default:
      return grpc::Status(StatusCode::INVALID_ARGUMENT,
                          "found unexpected category type");
  }
  return grpc::Status::OK;
}

ValidRapporConfig::ValidRapporConfig(const BasicRapporConfig &config)
    : prob_0_becomes_1_(config.prob_0_becomes_1()),
      prob_1_stays_1_(config.prob_1_stays_1()),
      num_bits_(0),
      num_hashes_(0),
      num_cohorts_(1) {}

ValidRapporConfig::~ValidRapporConfig() {}

uint32_t ValidRapporConfig::MinPower2Above(uint16_t x) {
  // See http://graphics.stanford.edu/~seander/bithacks.html#RoundUpPowerOf2
  if (x == 0) {
    return 1;
  }
  uint32_t v = x - 1;
  v |= v >> 1;
  v |= v >> 2;
  v |= v >> 4;
  v |= v >> 8;
  return v + 1;
}

// Returns the bit-index of |category| or -1 if |category| is not one of the
// basic RAPPOR categories (or if this object was not initialized with a
// BasicRapporConfig.)
int ValidRapporConfig::bit_index(const ValuePart &category) {
  std::string serialized_value;
  category.SerializeToString(&serialized_value);
  auto iterator = category_to_bit_index_.find(serialized_value);
  if (iterator == category_to_bit_index_.end()) {
    return -1;
  }
  return iterator->second;
}

}  // namespace rappor
}  // namespace validation
}  // namespace config
}  // namespace cobalt
