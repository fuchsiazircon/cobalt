// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_VALIDATION_RAPPOR_VALID_RAPPOR_CONFIG_H_
#define COBALT_CONFIG_VALIDATION_RAPPOR_VALID_RAPPOR_CONFIG_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "./observation.pb.h"
#include "config/report_configs.pb.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace config {
namespace validation {
namespace rappor {

using tensorflow_statusor::StatusOr;

class ValidRapporConfig {
 public:
  static StatusOr<std::unique_ptr<ValidRapporConfig>> GetValidRapporConfig(
      const RapporConfig& cfg);
  static StatusOr<std::unique_ptr<ValidRapporConfig>> GetValidRapporConfig(
      const BasicRapporConfig& cfg);
  ~ValidRapporConfig();

  float prob_0_becomes_1() { return prob_0_becomes_1_; }

  float prob_1_stays_1() { return prob_1_stays_1_; }

  uint32_t num_bits() { return num_bits_; }
  uint32_t num_hashes() { return num_hashes_; }
  uint32_t num_cohorts() { return num_cohorts_; }
  uint32_t num_cohorts_2_power() { return num_cohorts_2_power_; }

  // Returns the bit-index of |category| or -1 if |category| is not one of the
  // basic RAPPOR categories (or if this object was not initialized with a
  // BasicRapporConfig.)
  int bit_index(const ValuePart& category);

  // Gives access to the vector of Categories if this object was initialized
  // with a BasicRapporConfig.
  std::vector<ValuePart>& categories() { return categories_; }

 private:
  explicit ValidRapporConfig(const RapporConfig& cfg);
  explicit ValidRapporConfig(const BasicRapporConfig& cfg);

  grpc::Status ExtractCategories(const BasicRapporConfig& cfg);

  friend class ValidRapporConfigTest_TestMinPower2Above_Test;
  // Returns the least power of 2 greater than or equal to x.
  static uint32_t MinPower2Above(uint16_t x);

  float prob_0_becomes_1_;
  float prob_1_stays_1_;
  uint32_t num_bits_;

  // Used only in string RAPPOR
  uint32_t num_hashes_;
  uint32_t num_cohorts_;
  // This is the least power of 2 greater than or equal to num_cohorts_.
  uint32_t num_cohorts_2_power_;

  // Used only in Basic RAPPOR. |categories_| is the list of all categories. The
  // keys to |category_to_bit_index_| are serialized ValueParts.
  std::map<std::string, size_t> category_to_bit_index_;
  std::vector<ValuePart> categories_;
};

}  // namespace rappor
}  // namespace validation
}  // namespace config
}  // namespace cobalt

#endif  // COBALT_CONFIG_VALIDATION_RAPPOR_VALID_RAPPOR_CONFIG_H_
