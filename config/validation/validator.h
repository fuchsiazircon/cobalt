// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CONFIG_VALIDATION_VALIDATOR_H_
#define CONFIG_VALIDATION_VALIDATOR_H_

#ifdef __cplusplus
extern "C" {
#endif

char *getValidationErrorsForEncodedProto(char *proto, int proto_len);

#ifdef __cplusplus
}  // extern "C"

#include <memory>
#include "config/cobalt_config.pb.h"
#include "config/validation/encodings.h"
#include "config/validation/util/statusor.h"

namespace cobalt {
namespace config {
namespace validation {

using namespace google::protobuf;

// This represents a validated cobalt config
class ValidCobaltConfig {
 public:
  static util::StatusOr<ValidCobaltConfig> GetValidCobaltConfig(
      std::unique_ptr<CobaltConfig> cfg);

 private:
  ValidCobaltConfig(std::unique_ptr<CobaltConfig> cfg);
  std::unique_ptr<CobaltConfig> config_;
  std::vector<ValidEncodingConfig> encodings_;
};

}  // namespace validation
}  // namespace config
}  // namespace cobalt

#endif

#endif
