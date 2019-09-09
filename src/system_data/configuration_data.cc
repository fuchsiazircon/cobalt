// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/system_data/configuration_data.h"

namespace cobalt::config {

// static const int32_t kClearcutDemoSource = 177;
static const int32_t kFuchsiaCobaltShufflerInputDevel = 844;
static const int32_t kFuchsiaCobaltShufflerInputProd = 1176;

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

int32_t ConfigurationData::GetLogSource() const {
  switch (environment_) {
    case PROD:
      return kFuchsiaCobaltShufflerInputProd;
    case DEVEL:
      return kFuchsiaCobaltShufflerInputDevel;
  }
}

}  // namespace cobalt::config
