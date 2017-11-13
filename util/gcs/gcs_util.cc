// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/gcs/gcs_util.h"

#include "glog/logging.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/curl_http_transport.h"
#include "util/pem_util.h"

using googleapis::client::CurlHttpTransportFactory;
using googleapis::client::HttpTransportLayerConfig;
using googleapis::client::OAuth2Credential;
using googleapis::client::OAuth2ServiceAccountFlow;
using google_storage_api::StorageService;

namespace cobalt {
namespace util {
namespace gcs {

bool GcsUtil::InitFromDefaultPaths() { return false; }

bool GcsUtil::Init(const std::string ca_certs_path,
                   const std::string& service_account_json_path) {
  // Set up HttpTransportLayer.
  http_config_.reset(new HttpTransportLayerConfig);
  http_config_->ResetDefaultTransportFactory(
      new CurlHttpTransportFactory(http_config_.get()));
  http_config_->mutable_default_transport_options()->set_cacerts_path(
      ca_certs_path);

  // Set up OAuth 2.0 flow for a service account.
  googleapis::util::Status status;
  oath_flow_.reset(
      new OAuth2ServiceAccountFlow(http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "GcsUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }

  // Load the the contents of the service account json into a string.
  std::string json;
  PemUtil::ReadTextFile(service_account_json_path, &json);
  if (json.empty()) {
    LOG(ERROR) << "GcsUitl::Init(). Unable to read service account json from: "
               << service_account_json_path;
    return false;
  }
  // Initialize the flow with the contents of the service account json.
  oath_flow_->InitFromJson(json);
  oath_flow_->set_default_scopes(StorageService::SCOPES::DEVSTORAGE_READ_WRITE);

  // Construct the storage service.
  storage_service_.reset(
      new StorageService(http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "GcsUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }
  return true;
}

}  // namespace gcs
}  // namespace util
}  // namespace cobalt
