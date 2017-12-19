// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <vector>

#include "util/googleapis/bigquery_util.h"

#include "glog/logging.h"

#include "third_party/google-api-cpp-client/service_apis/bigquery/google/bigquery_api/bigquery_api.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/data/data_reader.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/curl_http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/client/transport/http_transport.h"
#include "third_party/google-api-cpp-client/src/googleapis/strings/stringpiece.h"

#include "util/crypto_util/base64.h"
#include "util/crypto_util/hash.h"
#include "util/pem_util.h"

using google_bigquery_api::BigqueryService;
using google_bigquery_api::Table;
using google_bigquery_api::TableDataInsertAllRequest;
using google_bigquery_api::TableDataInsertAllResponse;
using google_bigquery_api::TabledataResource_InsertAllMethod;
using google_bigquery_api::TablesResource_GetMethod;
using googleapis::client::CurlHttpTransportFactory;
using googleapis::client::HttpTransportLayerConfig;
using googleapis::client::JsonCppAssociativeArray;
using googleapis::client::JsonCppData;
using googleapis::client::NewUnmanagedInMemoryDataReader;
using googleapis::client::OAuth2Credential;
using googleapis::client::OAuth2ServiceAccountFlow;
using googleapis::StringPiece;

namespace cobalt {
namespace util {
namespace googleapis {

using crypto::byte;
using crypto::hash::DIGEST_SIZE;
using crypto::hash::Hash;

namespace {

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

}  // namespace

struct BigqueryUtil::Impl {
  ::googleapis::client::OAuth2Credential oauth_credential_;
  std::unique_ptr<google_bigquery_api::BigqueryService> bigquery_service_;
  std::unique_ptr<::googleapis::client::OAuth2ServiceAccountFlow> oauth_flow_;
  std::unique_ptr<::googleapis::client::HttpTransportLayerConfig> http_config_;
};

BigqueryUtil::BigqueryUtil() : impl_(new Impl()) {}

BigqueryUtil::~BigqueryUtil() {}

bool BigqueryUtil::InitFromDefaultPaths() {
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
  return Init(ca_certs_path, service_account_json_path);
}

bool BigqueryUtil::Init(const std::string ca_certs_path,
                        const std::string& service_account_json_path) {
  // Set up HttpTransportLayer.
  impl_->http_config_.reset(new HttpTransportLayerConfig);
  impl_->http_config_->ResetDefaultTransportFactory(
      new CurlHttpTransportFactory(impl_->http_config_.get()));
  impl_->http_config_->mutable_default_transport_options()->set_cacerts_path(
      ca_certs_path);

  // Set up OAuth 2.0 flow for a service account.
  ::googleapis::util::Status status;
  impl_->oauth_flow_.reset(new OAuth2ServiceAccountFlow(
      impl_->http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "BigqueryUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }

  // Load the the contents of the service account json into a string.
  std::string json;
  PemUtil::ReadTextFile(service_account_json_path, &json);
  if (json.empty()) {
    LOG(ERROR)
        << "BigqueryUitl::Init(). Unable to read service account json from: "
        << service_account_json_path;
    return false;
  }
  // Initialize the flow with the contents of the service account json.
  impl_->oauth_flow_->InitFromJson(json);
  impl_->oauth_flow_->set_default_scopes(BigqueryService::SCOPES::BIGQUERY);
  // Connect the credential with the AuthFlow.
  impl_->oauth_credential_.set_flow(impl_->oauth_flow_.get());

  // Construct the bigquery service.
  impl_->bigquery_service_.reset(
      new BigqueryService(impl_->http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "BigqueryUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }

  return true;
}

bool BigqueryUtil::InsertRows(const std::string& project_id,
                              const std::string& dataset_id,
                              const std::string& table_id,
                              const std::vector<std::string>& column_names,
                              const std::vector<BigqueryRow>& rows) {
  if (column_names.empty()) {
    LOG(ERROR) << "column_names is empty.";
    return false;
  }
  const size_t num_columns = column_names.size();
  if (rows.empty()) {
    LOG(ERROR) << "rows is empty.";
    return false;
  }
  const size_t num_rows = rows.size();
  // Build the request.
  Json::Value request_json;
  TableDataInsertAllRequest request_body(&request_json);
  request_body.set_kind("bigquery#tableDataInsertAllRequest");
  for (size_t row_index = 0; row_index < num_rows; row_index++) {
    Json::Value row_json;
    TableDataInsertAllRequest::TableDataInsertAllRequestRows row(&row_json);
    row.set_insert_id(rows[row_index].row_id);
    if (rows[row_index].values.size() != num_columns) {
      LOG(ERROR) << "size of row " << row_index << " is "
                 << rows[row_index].values.size()
                 << " but num_columns=" << num_columns;
      return false;
    }
    for (size_t column_index = 0; column_index < num_columns; column_index++) {
      // Note(rudominer) We operate directly on the Json::Value using the
      // lower-layer JsonCPP API here in order to set the "json" property of
      // the row because the higher layer API in the googleapis library,
      // namely "row.mutable_json().put()", was not successfully storing the
      // value. I suspect there is a bug in
      // JsonCppAssociativeArray<JsonCppData>.
      row_json["json"][column_names[column_index]] =
          ToJsonValue(&rows[row_index].values[column_index]);
    }
    request_body.mutable_rows().set(row_index, row);
  }
  std::unique_ptr<TabledataResource_InsertAllMethod> request(
      impl_->bigquery_service_->get_tabledata().NewInsertAllMethod(
          &(impl_->oauth_credential_), project_id, dataset_id, table_id,
          request_body));

  // Execute the request.
  Json::Value response_json;
  TableDataInsertAllResponse response(&response_json);
  auto status = request->ExecuteAndParseResponse(&response);
  if (status.ok()) {
    return true;
  }
  LOG(ERROR) << "Error attempting insert rows: " << status.ToString()
             << " response=|" << response_json.asString() << "|";
  return false;
}

bool BigqueryUtil::Ping(const std::string& project_id,
                        const std::string& dataset_id,
                        const std::string& table_id) {
  // Build the request.
  std::unique_ptr<TablesResource_GetMethod> request(
      impl_->bigquery_service_->get_tables().NewGetMethod(
          &(impl_->oauth_credential_), project_id, dataset_id, table_id));

  // Execute the request.
  Json::Value response_json;
  Table response(&response_json);
  auto status = request->ExecuteAndParseResponse(&response);
  if (status.ok()) {
    LOG(INFO) << "GetTable response: " << response_json;
    return true;
  }
  LOG(ERROR) << "Error attempting get table: " << status.ToString()
             << " response=|" << response_json << "|";
  return false;
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
