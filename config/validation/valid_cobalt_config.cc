// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstring>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "config/validation/valid_cobalt_config.h"
#include "grpc++/grpc++.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace config {
namespace validation {

namespace {

std::string formatId(uint32_t customer_id, uint32_t project_id,
                     uint32_t encoding_id) {
  std::ostringstream ss;
  ss << "(" << customer_id << ", " << project_id << ", " << encoding_id << ")";
  return ss.str();
}

}  // namespace

StatusOr<ValidCobaltConfig> ValidCobaltConfig::GetValidCobaltConfig(
    std::unique_ptr<CobaltConfig> cfg) {
  ValidCobaltConfig config(std::move(cfg));

  if (config.config_->encoding_configs_size() == 0 &&
      config.config_->metric_configs_size() == 0 &&
      config.config_->report_configs_size() == 0) {
    return grpc::Status(grpc::StatusCode::INVALID_ARGUMENT,
                        "The config is empty. This is probably not desired.");
  }

  std::set<std::string> seen_encoding_ids;
  while (config.config_->encoding_configs_size() > 0) {
    auto encodingOr = ValidEncodingConfig::GetValidEncodingConfig(
        std::unique_ptr<EncodingConfig>(
            config.config_->mutable_encoding_configs()->ReleaseLast()));
    if (!encodingOr.ok()) {
      return encodingOr.status();
    }
    auto encoding = encodingOr.ConsumeValueOrDie();
    auto key =
        formatId(encoding.customer_id(), encoding.project_id(), encoding.id());
    if (seen_encoding_ids.find(key) != seen_encoding_ids.end()) {
      std::ostringstream err;
      err << "Encoding id " << key
          << " is repeated. Encoding ids must be unique";
      return grpc::Status(grpc::StatusCode::INVALID_ARGUMENT, err.str());
    }
    seen_encoding_ids.insert(key);
    config.encodings_.push_back(std::move(encoding));
  }
  return config;
}

ValidCobaltConfig::ValidCobaltConfig(std::unique_ptr<CobaltConfig> cfg)
    : config_(std::move(cfg)) {}

}  // namespace validation
}  // namespace config
}  // namespace cobalt
