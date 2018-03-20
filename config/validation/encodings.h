// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CONFIG_VALIDATION_ENCODINGS_H_
#define CONFIG_VALIDATION_ENCODINGS_H_

#include <memory>
#include "config/cobalt_config.pb.h"
#include "config/validation/rappor/valid_rappor_config.h"

namespace cobalt {
namespace config {
namespace validation {

using namespace google::protobuf;

// This represents a validated cobalt config
class ValidEncodingConfig {
 public:
  static util::StatusOr<ValidEncodingConfig> GetValidEncodingConfig(
      std::unique_ptr<EncodingConfig> cfg);

 private:
  ValidEncodingConfig(std::unique_ptr<EncodingConfig> cfg);
  std::unique_ptr<EncodingConfig> encoding_;
  std::unique_ptr<rappor::ValidRapporConfig> rappor_config_;
};

}  // namespace validation
}  // namespace config
}  // namespace cobalt

#endif
