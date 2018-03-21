// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstring>
#include <string>
#include <utility>

#include "config/validation/valid_cobalt_config.h"
#include "grpc++/grpc++.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace config {
namespace validation {

StatusOr<ValidCobaltConfig> ValidCobaltConfig::GetValidCobaltConfig(
    std::unique_ptr<CobaltConfig> cfg) {
  ValidCobaltConfig config(std::move(cfg));

  if (config.config_->encoding_configs_size() == 0 &&
      config.config_->metric_configs_size() == 0 &&
      config.config_->report_configs_size() == 0) {
    return grpc::Status(grpc::StatusCode::INVALID_ARGUMENT,
                        "The config is empty. This is probably not desired.");
  }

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
