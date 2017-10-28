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

#include "analyzer/report_master/auth_enforcer.h"

#include "glog/logging.h"
#include "third_party/rapidjson/rapidjson/document.h"
#include "util/crypto_util/base64.h"

namespace cobalt {
namespace analyzer {

const char kUserInfoKey[] = "x-endpoint-api-userinfo";

grpc::Status GetEmailFromServerContext(grpc::ServerContext* context, std::string* email) {
  auto client_metadata = context->client_metadata();
  auto user_info = client_metadata.find(kUserInfoKey);

  if (user_info == client_metadata.end()) {
    return grpc::Status(grpc::StatusCode::UNAUTHENTICATED,
        "Call to the Report Master was not authenticated.");
  }

  grpc::Status could_not_authorize(grpc::StatusCode::PERMISSION_DENIED,
      "Could not authorize the user.");

  std::string encoded_user_info(user_info->second.data(), user_info->second.size());
  std::string decoded_user_info;
  if (!cobalt::crypto::Base64Decode(encoded_user_info, &decoded_user_info)) {
    LOG(ERROR) << "User info could not be decoded: " << user_info->second;
    return could_not_authorize;
  }

  rapidjson::Document user_info_doc;
  user_info_doc.Parse(decoded_user_info.c_str());

  if (user_info_doc.HasParseError() || !user_info_doc.IsObject()
      || !user_info_doc.HasMember("email")
      || !user_info_doc["email"].IsString()) {
    LOG(ERROR) << "Could not get email from user info: " << decoded_user_info;
    return could_not_authorize;
  }

  *email = user_info_doc["email"].GetString();
  return grpc::Status::OK;
}

grpc::Status NullEnforcer::CheckAuthorization(grpc::ServerContext* context,
    uint32_t customer_id, uint32_t project_id, uint32_t report_config_id) {
  return grpc::Status::OK;
}

grpc::Status GoogleEmailEnforcer::CheckAuthorization(grpc::ServerContext* context,
    uint32_t customer_id, uint32_t project_id, uint32_t report_config_id) {
  std::string email;
  auto status = GetEmailFromServerContext(context, &email);
  if (!status.ok()) {
    return status;
  }

  if (!CheckGoogleEmail(email)) {
    LOG(INFO) << "Rejected attempt to use the API by: " << email;
    return grpc::Status(grpc::StatusCode::PERMISSION_DENIED,
        "This deployment of the report master requires google.com credentials.");
  }

  return grpc::Status::OK;
}

// Checks that this is a valid google.com email address.
bool GoogleEmailEnforcer::CheckGoogleEmail(std::string email) {
  size_t at = email.find_first_of('@');
  if (at == std::string::npos) {
    return false;
  }

  // Usernames must be no more than 14 letters long.
  if (at > 14) {
    return false;
  }

  // Usernames must be composed of lower case letters only.
  for (size_t i = 0; i < at; i++) {
    char c = email[i];
    if (c > 'z' || c < 'a') {
      return false;
    }
  }

  // Only google.com email addresses.
  if (email.substr(at).compare("@google.com") != 0) {
    return false;
  }

  return true;
}


}  // namespace analyzer
}  // namespace cobalt
