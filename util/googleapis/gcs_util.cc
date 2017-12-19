// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/googleapis/gcs_util.h"

#include "glog/logging.h"

#include "third_party/google-api-cpp-client/service_apis/storage/google/storage_api/storage_api.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/data/data_reader.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/curl_http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/strings/stringpiece.h"
#include "third_party/google-api-cpp-client/src/googleapis/util/status.h"

#include "util/googleapis/common_util.h"
#include "util/pem_util.h"

using google_storage_api::BucketsResource_GetMethod;
using google_storage_api::ObjectsResource_InsertMethod;
using google_storage_api::StorageService;
using googleapis::client::CurlHttpTransportFactory;
using googleapis::client::HttpTransportLayerConfig;
using googleapis::client::NewUnmanagedInMemoryDataReader;
using googleapis::client::OAuth2Credential;
using googleapis::client::OAuth2ServiceAccountFlow;
using googleapis::StringPiece;

namespace cobalt {
namespace util {
namespace googleapis {

struct GcsUtil::Impl : public internal::ImplBase {
  std::unique_ptr<google_storage_api::StorageService> storage_service_;
};

GcsUtil::GcsUtil() : impl_(new Impl()) {}

GcsUtil::~GcsUtil() {}

bool GcsUtil::InitFromDefaultPaths() {
  if (!internal::InitFromDefaultPaths(
          StorageService::SCOPES::DEVSTORAGE_READ_WRITE, impl_.get())) {
    return false;
  }
  return InitStorageService();
}

bool GcsUtil::Init(const std::string ca_certs_path,
                   const std::string& service_account_json_path) {
  if (!internal::Init(ca_certs_path, service_account_json_path,
                      StorageService::SCOPES::DEVSTORAGE_READ_WRITE,
                      impl_.get())) {
    return false;
  }
  return InitStorageService();
}

bool GcsUtil::InitStorageService() {
  // Construct the storage service.
  ::googleapis::util::Status status;
  impl_->storage_service_.reset(
      new StorageService(impl_->http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "GcsUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }

  return true;
}

grpc::Status GcsUtil::Upload(const std::string& bucket, const std::string& path,
                             const std::string mime_type, const char* data,
                             size_t num_bytes, uint32_t timeout_seconds) {
  // Build the request.
  StringPiece str;
  str.set(data, num_bytes);
  std::unique_ptr<ObjectsResource_InsertMethod> request(
      impl_->storage_service_->get_objects().NewInsertMethod(
          &(impl_->oauth_credential_), bucket, nullptr, mime_type.c_str(),
          NewUnmanagedInMemoryDataReader(str)));
  request->set_name(path);

  request->mutable_http_request()->mutable_options()->set_timeout_ms(
      1000 * timeout_seconds);

  // Execute the request.
  Json::Value value;
  google_storage_api::Object response(&value);
  auto status = request->ExecuteAndParseResponse(&response);
  if (!status.ok()) {
    LOG(ERROR) << "Error attempting upload: " << status.ToString()
               << " response=|" << value << "|";
  }

  return internal::ToGrpcStatus(status);
}

bool GcsUtil::Ping(const std::string& bucket) {
  // Construct the request.
  std::unique_ptr<BucketsResource_GetMethod> request(
      impl_->storage_service_->get_buckets().NewGetMethod(
          &(impl_->oauth_credential_), bucket));

  // Execute the request.
  auto status = request->Execute();
  if (status.ok()) {
    return true;
  }
  LOG(ERROR) << "Error attempting to ping bucket: " << status.ToString();
  return false;
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
