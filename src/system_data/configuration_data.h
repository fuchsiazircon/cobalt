//
// Created by camrdale on 9/9/19.
//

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

class ConfigurationData {
 public:
  explicit ConfigurationData(Environment environment) : environment_(environment) {}

  Environment GetEnvironment() const { return environment_; }

  const char* GetEnvironmentString() const {
    switch (environment_) {
      case PROD:
        return "PROD";
      case DEVEL:
        return "DEVEL";
    }
  }

 private:
  const Environment environment_;
};

}  // namespace cobalt::config

#endif  // COBALT_SRC_SYSTEM_DATA_CONFIGURATION_DATA_H_
