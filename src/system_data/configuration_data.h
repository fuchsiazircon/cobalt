// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_SYSTEM_DATA_CONFIGURATION_DATA_H_
#define COBALT_SRC_SYSTEM_DATA_CONFIGURATION_DATA_H_

namespace cobalt::config {

// The environment that the Cobalt system should talk to.
enum Environment {
  // The default prod environment.
  PROD = 0,

  // The devel environment.
  DEVEL = 1
};

const char* EnvironmentString(const Environment& environment) {
  switch (environment) {
    case PROD:
      return "PROD";
    case DEVEL:
      return "DEVEL";
  }
}

class ConfigurationData {
 public:
  explicit ConfigurationData(Environment environment) : environment_(environment) {}

  Environment GetEnvironment() const { return environment_; }

  const char* GetEnvironmentString() const {
    return EnvironmentString(environment_);
  }

 private:
  const Environment environment_;
};

}  // namespace cobalt::config

#endif  // COBALT_SRC_SYSTEM_DATA_CONFIGURATION_DATA_H_
