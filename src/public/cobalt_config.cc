// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/public/cobalt_config.h"

namespace cobalt {

bool CobaltConfig::IsLocal() const {
  for (const auto &pipeline : pipelines) {
    if (pipeline.environment == system_data::Environment::LOCAL) {
      return true;
    }
  }

  return false;
}

}  // namespace cobalt
