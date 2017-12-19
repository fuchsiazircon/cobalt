// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/googleapis/common_util.h"

#include "glog/logging.h"

#include "third_party/google-api-cpp-client/service_apis/storage/google/storage_api/storage_api.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/data/data_reader.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/curl_http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/strings/stringpiece.h"
#include "third_party/google-api-cpp-client/src/googleapis/util/status.h"

#include "util/crypto_util/base64.h"
#include "util/crypto_util/hash.h"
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
namespace internal {

using crypto::byte;
using crypto::hash::DIGEST_SIZE;
using crypto::hash::Hash;

grpc::Status ToGrpcStatus(const ::googleapis::util::Status& status) {
  grpc::StatusCode grpc_code = grpc::OK;
  switch (status.error_code()) {
    case ::googleapis::util::error::OK:
      break;
    case ::googleapis::util::error::CANCELLED:
      grpc_code = grpc::CANCELLED;
      break;
    case ::googleapis::util::error::INVALID_ARGUMENT:
      grpc_code = grpc::INVALID_ARGUMENT;
      break;
    case ::googleapis::util::error::DEADLINE_EXCEEDED:
      grpc_code = grpc::DEADLINE_EXCEEDED;
      break;
    case ::googleapis::util::error::NOT_FOUND:
      grpc_code = grpc::NOT_FOUND;
      break;
    case ::googleapis::util::error::ALREADY_EXISTS:
      grpc_code = grpc::ALREADY_EXISTS;
      break;
    case ::googleapis::util::error::PERMISSION_DENIED:
      grpc_code = grpc::PERMISSION_DENIED;
      break;
    case ::googleapis::util::error::RESOURCE_EXHAUSTED:
      grpc_code = grpc::RESOURCE_EXHAUSTED;
      break;
    case ::googleapis::util::error::FAILED_PRECONDITION:
      grpc_code = grpc::FAILED_PRECONDITION;
      break;
    case ::googleapis::util::error::ABORTED:
      grpc_code = grpc::ABORTED;
      break;
    case ::googleapis::util::error::OUT_OF_RANGE:
      grpc_code = grpc::OUT_OF_RANGE;
      break;
    case ::googleapis::util::error::UNIMPLEMENTED:
      grpc_code = grpc::UNIMPLEMENTED;
      break;
    case ::googleapis::util::error::INTERNAL:
      grpc_code = grpc::INTERNAL;
      break;
    case ::googleapis::util::error::UNAVAILABLE:
      grpc_code = grpc::UNAVAILABLE;
      break;
    case ::googleapis::util::error::DATA_LOSS:
      grpc_code = grpc::DATA_LOSS;
      break;
    default:
      grpc_code = grpc::UNKNOWN;
  }
  return grpc::Status(grpc_code, status.error_message());
}

bool InitFromDefaultPaths(const std::string oauth2_scope, ImplBase* impl) {
  // When ReportMaster is deployed to Google Container Engine, the environment
  // variable "GRPC_DEFAULT_SSL_ROOTS_FILE_PATH" is set in the file
  // //kubernetes/cobalt_common/Dockerfile
  char* p = std::getenv("GRPC_DEFAULT_SSL_ROOTS_FILE_PATH");
  if (!p) {
    LOG(ERROR) << "The environment variable GRPC_DEFAULT_SSL_ROOTS_FILE_PATH "
                  "is not set.";
    return false;
  }
  std::string ca_certs_path(p);

  // When ReportMaster is deployed to Google Container Engine, the environment
  // variable "COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS" is set in the
  // file //kubernets/report_master/Dockerfile
  p = std::getenv("COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS");
  if (!p) {
    LOG(ERROR)
        << "The environment variable "
           "COBALT_REPORT_WRITER_SERVICE_ACCOUNT_CREDENTIALS is not set.";
    return false;
  }
  std::string service_account_json_path(p);
  return Init(ca_certs_path, service_account_json_path, oauth2_scope, impl);
}

bool Init(const std::string ca_certs_path,
          const std::string& service_account_json_path,
          const std::string oauth2_scope, ImplBase* impl) {
  // Set up HttpTransportLayer.
  impl->http_config_.reset(new HttpTransportLayerConfig);
  impl->http_config_->ResetDefaultTransportFactory(
      new CurlHttpTransportFactory(impl->http_config_.get()));
  impl->http_config_->mutable_default_transport_options()->set_cacerts_path(
      ca_certs_path);

  // Set up OAuth 2.0 flow for a service account.
  ::googleapis::util::Status status;
  impl->oauth_flow_.reset(new OAuth2ServiceAccountFlow(
      impl->http_config_->NewDefaultTransport(&status)));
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
  impl->oauth_flow_->InitFromJson(json);
  impl->oauth_flow_->set_default_scopes(oauth2_scope);
  // Connect the credential with the AuthFlow.
  impl->oauth_credential_.set_flow(impl->oauth_flow_.get());

  return true;
}

// Copies the value from |value| into the returned Json::Value.
Json::Value ToJsonValue(const cobalt::ValuePart* value) {
  switch (value->data_case()) {
    case ValuePart::kStringValue:
      return Json::Value(value->string_value());

    case ValuePart::kIntValue:
      return Json::Value(value->int_value());

    case ValuePart::kDoubleValue:
      return Json::Value(value->double_value());

    case ValuePart::kBlobValue: {
      // Build the Sha256 hash of the blob.
      byte hash_bytes[DIGEST_SIZE];
      const std::string& blob = value->blob_value();
      Hash(reinterpret_cast<const byte*>(&blob[0]), blob.size(), hash_bytes);
      // Return the Base64 encoding of the Sha256 hash of the blob.
      std::string encoded;
      crypto::Base64Encode(hash_bytes, DIGEST_SIZE, &encoded);
      return Json::Value(encoded);
    }

    case ValuePart::kIndexValue: {
      std::ostringstream stream;
      stream << "<index " << value->index_value() << ">";
      return Json::Value(stream.str());
    }

    default:
      return Json::Value("<Unrecognized value data type>");
  }
}

}  // namespace internal
}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
