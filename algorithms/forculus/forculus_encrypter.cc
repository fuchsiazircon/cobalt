// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "algorithms/encoder/forculus_encrypter.h"

#include <cstring>

#include "algorithms/forculus/field_element.h"
#include "algorithms/forculus/polynomial_computations.h"
#include "util/crypto_util/cipher.h"
#include "util/crypto_util/mac.h"

namespace cobalt {
namespace forculus {

using crypto::hmac::HMAC;
using crypto::SymmetricCipher;
using encoder::ClientSecret;
using util::CalendarDate;
using util::kInvalidDayIndex;

class ForculusConfigValidator {
 public:
  ForculusConfigValidator(const ForculusConfig& config,
                          const ClientSecret& client_secret) :
      threshold_(config.threshold()), epoch_type_(config.epoch_type()) {
    valid_ = false;
    if (!client_secret.valid()) {
      return;
    }
    if (threshold_ < 2 || threshold_ >= 1000000) {
      return;
    }
    valid_ = true;
  }

  const uint32_t& threshold() {
    return threshold_;
  }

  const EpochType& epoch_type() {
    return epoch_type_;
  }

  bool valid() {
    return valid_;
  }

 private:
  bool valid_;
  uint32_t threshold_;
  EpochType epoch_type_;
};

ForculusEncrypter::ForculusEncrypter(const ForculusConfig& config,
    uint32_t metric_id, std::string metric_part_name,
    ClientSecret client_secret) :
    config_(new ForculusConfigValidator(config, client_secret)),
    metric_id_(metric_id), metric_part_name_(std::move(metric_part_name)),
    client_secret_(std::move(client_secret)) {}

ForculusEncrypter::~ForculusEncrypter() {}

ForculusEncrypter::Status ForculusEncrypter::Encrypt(
    const std::string& plaintext, const CalendarDate& observation_date,
    ForculusObservation *observation_out) {
  if (!config_->valid()) {
    return kInvalidConfig;
  }
  uint32_t day_index = util::CalendarDateToDayIndex(observation_date);
  if (day_index == kInvalidDayIndex) {
    // TODO(rudominer) Accept a day_index instead of a CalendarDate.
    return kInvalidConfig;
  }

  // TODO(rudominer) Compute the epoch_index from the day_index
  uint32_t epoch_index = day_index;

  const uint32_t& threshold = config_->threshold();

  // We now derive a master key based on the following data:
  // epoch_index, metric_id, metric_part_name, threshold, plaintext. We use the
  // epoch_index as an HMAC key and the rest of the values as HMAC input.
  std::vector<byte> master_key_material(sizeof(metric_id_) +
      metric_part_name_.size() + sizeof(threshold) + plaintext.size());
  std::memcpy(master_key_material.data(), &metric_id_, sizeof(metric_id_));
  size_t index = sizeof(metric_id_);
  std::memcpy(master_key_material.data() + index,
      metric_part_name_.data(), metric_part_name_.size());
  index += metric_part_name_.size();
  std::memcpy(master_key_material.data() + index,
      &threshold, sizeof(threshold));
  index += sizeof(threshold);
  std::memcpy(master_key_material.data() + index, plaintext.data(),
              plaintext.size());
  byte master_key[crypto::hmac::TAG_SIZE];
  if (!HMAC(reinterpret_cast<const byte*>(&epoch_index), sizeof(epoch_index),
      master_key_material.data(), master_key_material.size(), master_key)) {
    return kEncryptionFailed;
  }

  // Derive |threshold| elements in the Forculus field to be the coefficients of
  // a polynomial of degree |threshold| - 1. We do this by invoking HMAC()
  // on the master_key with successive HMAC keys 0, 1, 2, ...
  std::vector<FieldElement> coefficients;
  for (uint32_t i = 0; i < threshold; i++) {
    std::vector<byte> coefficient_bytes(crypto::hmac::TAG_SIZE);
    if (!HMAC(reinterpret_cast<const byte*>(&i), sizeof(i), master_key,
        sizeof(master_key), coefficient_bytes.data())) {
      return kEncryptionFailed;
    }
    coefficients.emplace_back(std::move(coefficient_bytes));
  }

  // Use coefficients[0] as the symmetric key to perform deterministic
  // encryption of the plaintext.
  SymmetricCipher cipher;
  cipher.setKey(coefficients[0].KeyBytes());
  // We use a zero-nonce to achieve deterministic encryption.
  static const byte kZeroNonce[SymmetricCipher::NONCE_SIZE] = {0};
  std::vector<byte> ciphertext;
  if (!cipher.encrypt(kZeroNonce,
      reinterpret_cast<const byte*>(plaintext.data()),
      plaintext.size(), &ciphertext)) {
    return kEncryptionFailed;
  }

  // Derive a field element to be the x-value of a point on the polynomial.
  // The derivation depends on both the master_key and the client secret.
  // We use the master_key as the HMAC key and the client_secret as the
  // HMAC argument.
  std::vector<byte> element_bytes(crypto::hmac::TAG_SIZE);
  if (!HMAC(master_key, sizeof(master_key),
      client_secret_.data(), ClientSecret::kNumSecretBytes,
      element_bytes.data())) {
    return kEncryptionFailed;
  }
  FieldElement point_x(std::move(element_bytes));

  // Evaluate the polynomial at point_x to yield point_y.
  FieldElement point_y = Evaluate(coefficients, point_x);

  // Build the return value.
  point_x.CopyBytesToString(observation_out->mutable_point_x());
  point_y.CopyBytesToString(observation_out->mutable_point_y());
  observation_out->mutable_ciphertext()->assign(
      reinterpret_cast<const char*>(ciphertext.data()), ciphertext.size());
  return kOK;
}

}  // namespace forculus

}  // namespace cobalt

