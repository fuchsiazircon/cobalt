// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_VALIDATION_VALID_COBALT_CONFIG_H_
#define COBALT_CONFIG_VALIDATION_VALID_COBALT_CONFIG_H_

#include "config/validation/validator.h"

#include <memory>
#include <vector>

#include "config/cobalt_config.pb.h"
#include "config/validation/encodings.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace config {
namespace validation {

using tensorflow_statusor::StatusOr;

// This represents a validated CobaltConfig object. If this object is
// successfully constructed, then you can safely say that this will always
// contain a fully validated config.
class ValidCobaltConfig {
 public:
  static StatusOr<ValidCobaltConfig> GetValidCobaltConfig(
      std::unique_ptr<CobaltConfig> cfg);

 private:
  explicit ValidCobaltConfig(std::unique_ptr<CobaltConfig> cfg);

  std::unique_ptr<CobaltConfig> config_;
  std::vector<ValidEncodingConfig> encodings_;
};

}  // namespace validation
}  // namespace config
}  // namespace cobalt

#endif  // COBALT_CONFIG_VALIDATION_VALID_COBALT_CONFIG_H_
