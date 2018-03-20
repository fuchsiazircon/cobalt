// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstring>
#include <string>
#include <utility>

#include "config/validation/validator.h"
#include "grpc++/grpc++.h"
#include "third_party/tensorflow_statusor/statusor.h"

char *getValidationErrorsForEncodedProto(char *proto, int proto_len) {
  std::string strProto(proto, proto_len);
  auto cfg = std::make_unique<cobalt::CobaltConfig>();
  cfg->ParseFromString(strProto);

  auto validCfg(
      cobalt::config::validation::ValidCobaltConfig::GetValidCobaltConfig(
          std::move(cfg)));
  if (!validCfg.ok()) {
    std::string msg = validCfg.status().error_message();
    int n = msg.length() + 1;
    char *retval = reinterpret_cast<char *>(malloc(n * sizeof(char)));
    snprintf(retval, n, "%s", msg.c_str());
    return retval;
  }

  return nullptr;
}

namespace cobalt {
namespace config {
namespace validation {

util::StatusOr<ValidCobaltConfig> ValidCobaltConfig::GetValidCobaltConfig(
    std::unique_ptr<CobaltConfig> cfg) {
  ValidCobaltConfig config(std::move(cfg));

  while (config.config_->encoding_configs_size() > 0) {
    auto encodingOr = ValidEncodingConfig::GetValidEncodingConfig(
        std::unique_ptr<EncodingConfig>(
            config.config_->mutable_encoding_configs()->ReleaseLast()));
    if (!encodingOr.ok()) {
      return encodingOr.status();
    }
    config.encodings_.push_back(encodingOr.ConsumeValueOrDie());
  }

  return config;
}

ValidCobaltConfig::ValidCobaltConfig(std::unique_ptr<CobaltConfig> cfg)
    : config_(std::move(cfg)) {}

}  // namespace validation
}  // namespace config
}  // namespace cobalt
