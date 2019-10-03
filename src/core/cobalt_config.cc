// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/core/cobalt_config.h"

namespace cobalt::core {

bool CobaltConfig::IsLocal() const {
  return std::find(environments.begin(), environments.end(), system_data::Environment::LOCAL) !=
         environments.end();
}

}  // namespace cobalt::core
