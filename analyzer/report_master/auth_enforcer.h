// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef COBALT_ANALYZER_REPORT_MASTER_AUTH_ENFORCER_H_
#define COBALT_ANALYZER_REPORT_MASTER_AUTH_ENFORCER_H_

#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class AuthEnforcer {
 public:
  virtual grpc::Status CheckAuthorization(grpc::ServerContext* context,
      uint32_t customer_id, uint32_t project_id, uint32_t report_config_id)=0;
  virtual ~AuthEnforcer()=default;
};

class NullEnforcer final : public AuthEnforcer {
 public:
  grpc::Status CheckAuthorization(grpc::ServerContext* context,
      uint32_t customer_id, uint32_t project_id, uint32_t report_config_id) override;
  virtual ~NullEnforcer()=default;
};

class GoogleEmailEnforcer final : public AuthEnforcer {
 public:
  grpc::Status CheckAuthorization(grpc::ServerContext* context,
      uint32_t customer_id, uint32_t project_id, uint32_t report_config_id) override;
  virtual ~GoogleEmailEnforcer()=default;
  bool CheckGoogleEmail(std::string email);
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_AUTH_ENFORCER_H_
