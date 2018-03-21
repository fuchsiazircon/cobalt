// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstring>
#include <memory>
#include <string>
#include <utility>

#include "config/cobalt_config.pb.h"
#include "config/validation/valid_cobalt_config.h"
#include "config/validation/validator.h"

char *getValidationErrorsForEncodedCobaltConfigProto(const char *cobalt_config,
                                                     int cobalt_config_len) {
  std::string strProto(cobalt_config, cobalt_config_len);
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

  char *no_error = reinterpret_cast<char *>(malloc(1 * sizeof(char)));
  no_error[0] = '\0';
  return no_error;
}
