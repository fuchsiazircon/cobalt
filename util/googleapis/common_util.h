// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_GOOGLEAPIS_COMMON_UTIL_H_
#define COBALT_UTIL_GOOGLEAPIS_COMMON_UTIL_H_

// This file contains common code that has been factored out of the
// implementations of GcsUtil and BigqueryUtil. It is intended to be
// internal code only used by the implementations in the current directory.

#include <memory>
#include <string>
#include <vector>

#include "grpc++/grpc++.h"

#include "./observation.pb.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/util/status.h"
#include "third_party/jsoncpp/include/json/json.h"

namespace cobalt {
namespace util {
namespace googleapis {
namespace internal {
// Converts a GoolgeApis status to a Grpc status.
grpc::Status ToGrpcStatus(const ::googleapis::util::Status& status);

// Copies the value from |value| into the returned Json::Value.
Json::Value ToJsonValue(const cobalt::ValuePart* value);

// A base struct that the Impls in this directory inherit from.
struct ImplBase {
  ::googleapis::client::OAuth2Credential oauth_credential_;
  std::unique_ptr<::googleapis::client::OAuth2ServiceAccountFlow> oauth_flow_;
  std::unique_ptr<::googleapis::client::HttpTransportLayerConfig> http_config_;
};

// Initializes |impl| using default file paths for the CA root
// certificates and service account json.
//
// The path to the CA root cert file is read from the environment varialbe
// "GRPC_DEFAULT_SSL_ROOTS_FILE_PATH". The path to the service account
// json file is read from the environment variable
// "GOOGLE_APPLICATION_CREDENTIALS".
//
// |oauth2_scope| will be used as the scope to request from the Google
// authorization service when requesting access tokens.
//
// Returns true on success. On failure, logs an Error and returns false.
// If this method returns false, do not continue to use |impl|.
// Discard it and try again.
bool InitFromDefaultPaths(const std::string oauth2_scope, ImplBase* impl);

// Initializes |impl| by reading the CA root certificates and
// service account json from the given paths.
//
// |oauth2_scope| will be used as the scope to request from the Google
// authorization service when requesting access tokens.
//
// Returns true on success. On failure, logs an Error and returns false.
// If this method returns false, do not continue to use |impl|.
// Discard this instance and try again.
//
// ca_certs_path. The path to a file containing a PEM encoding of CA root
// certificates.
//
// service_account_json_path. The path to a json file containg a Google
// service account private key.
bool Init(const std::string ca_certs_path,
          const std::string& service_account_json_path,
          const std::string oauth2_scope, ImplBase* impl);

}  // namespace internal
}  // namespace googleapis
}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_GOOGLEAPIS_COMMON_UTIL_H_
