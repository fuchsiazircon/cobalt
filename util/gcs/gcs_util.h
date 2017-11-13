// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_GCS_GCS_UTIL_H_
#define COBALT_UTIL_GCS_GCS_UTIL_H_

#include <memory>
#include <string>
#include <vector>

#include "third_party/google-api-cpp-client/service_apis/storage/google/storage_api/storage_api.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/http_transport.h"

namespace cobalt {
namespace util {
namespace gcs {

class GcsUtil {
 public:
  // Initializes this instance by reading the data from the default paths.
  // Returns true on success. On failure, logs an Error and returns false.
  // If this method returns false, do not continue to use this instance.
  // Discard this instance and try again.
  bool InitFromDefaultPaths();

  // Initializes this instance by reading the data from the given paths.
  // Returns true on success. On failure, logs an Error and returns false.
  // If this method returns false, do not continue to use this instance.
  // Discard this instance and try again.
  //
  // ca_certs_path. The path to a file containing a PEM encoding of CA root
  // certificates.
  //
  // service_account_json_path. The path to a json file containg a Google
  // service account private key.
  bool Init(const std::string ca_certs_path,
            const std::string& service_account_json_path);

  bool Upload(const std::string& bucket, const std::string& path,
              const std::string mime_type, const char* data, size_t num_bytes);

 private:
  googleapis::client::OAuth2Credential credential_;
  std::unique_ptr<google_storage_api::StorageService> storage_service_;
  std::unique_ptr<googleapis::client::OAuth2ServiceAccountFlow> oath_flow_;
  std::unique_ptr<googleapis::client::HttpTransportLayerConfig> http_config_;
};

}  // namespace gcs
}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_GCS_GCS_UTIL_H_
