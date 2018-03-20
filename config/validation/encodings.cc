// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <google/protobuf/stubs/strutil.h>
#include <sstream>
#include <utility>

#include "config/validation/encodings.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace config {
namespace validation {

#define STORE_OR_RETURN(config, store, rexpr)                             \
  if (!rexpr.ok()) {                                                      \
    return grpc::Status(                                                  \
        rexpr.status().error_code(),                                      \
        google::protobuf::StrCat(                                         \
            "Encoding (", config.encoding_->customer_id(), ", ",          \
            config.encoding_->project_id(), ", ", config.encoding_->id(), \
            "): ", rexpr.status().error_message()));                      \
  }                                                                       \
  store.reset(rexpr.ConsumeValueOrDie().release());

util::StatusOr<ValidEncodingConfig> ValidEncodingConfig::GetValidEncodingConfig(
    std::unique_ptr<EncodingConfig> cfg) {
  ValidEncodingConfig config(std::move(cfg));

  switch (config.encoding_->config_case()) {
    case EncodingConfig::ConfigCase::kRappor: {
      auto rapporOr = rappor::ValidRapporConfig::GetValidRapporConfig(
          *config.encoding_->release_rappor());
      STORE_OR_RETURN(config, config.rappor_config_, rapporOr);
      break;
    }
    case EncodingConfig::ConfigCase::kBasicRappor: {
      auto rapporOr = rappor::ValidRapporConfig::GetValidRapporConfig(
          *config.encoding_->release_basic_rappor());
      STORE_OR_RETURN(config, config.rappor_config_, rapporOr);
      break;
    }
    default:
      // We only care about rappor
      break;
  }

  return config;
}

ValidEncodingConfig::ValidEncodingConfig(std::unique_ptr<EncodingConfig> cfg)
    : encoding_(std::move(cfg)) {}

}  // namespace validation
}  // namespace config
}  // namespace cobalt
