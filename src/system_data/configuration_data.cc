// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/system_data/configuration_data.h"

namespace cobalt::config {

const char* EnvironmentString(const Environment& environment) {
  switch (environment) {
    case PROD:
      return "PROD";
    case DEVEL:
      return "DEVEL";
  }
}

std::ostream& operator<<(std::ostream& os, Environment environment) {
  return os << EnvironmentString(environment);
}

}  // namespace cobalt::config
