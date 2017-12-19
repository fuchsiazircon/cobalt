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
#include "third_party/google-api-cpp-client/src/googleapis/util/status.h"

#include "util/googleapis/common_util.h"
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

struct BigqueryUtil::Impl : public internal::ImplBase {
  std::unique_ptr<google_bigquery_api::BigqueryService> bigquery_service_;
};

BigqueryUtil::BigqueryUtil() : impl_(new Impl()) {}

BigqueryUtil::~BigqueryUtil() {}

bool BigqueryUtil::InitFromDefaultPaths() {
  if (!internal::InitFromDefaultPaths(BigqueryService::SCOPES::BIGQUERY,
                                      impl_.get())) {
    return false;
  }
  return InitBigqueryService();
}

bool BigqueryUtil::Init(const std::string ca_certs_path,
                        const std::string& service_account_json_path) {
  if (!internal::Init(ca_certs_path, service_account_json_path,
                      BigqueryService::SCOPES::BIGQUERY, impl_.get())) {
    return false;
  }
  return InitBigqueryService();
}

bool BigqueryUtil::InitBigqueryService() {
  // Construct the bigquery service.
  ::googleapis::util::Status status;
  impl_->bigquery_service_.reset(
      new BigqueryService(impl_->http_config_->NewDefaultTransport(&status)));
  if (!status.ok()) {
    LOG(ERROR) << "BigqueryUitl::Init(). Error creating new Http transport: "
               << status.ToString();
    return false;
  }

  return true;
}

grpc::Status BigqueryUtil::InsertRows(
    const std::string& project_id, const std::string& dataset_id,
    const std::string& table_id, const std::vector<std::string>& column_names,
    const std::vector<BigqueryRow>& rows, uint32_t timeout_seconds) {
  // Validate the input.
  if (column_names.empty()) {
    LOG(ERROR) << "column_names is empty.";
    return grpc::Status(grpc::INVALID_ARGUMENT, "column_names is empty.");
  }
  const size_t num_columns = column_names.size();
  if (rows.empty()) {
    LOG(ERROR) << "rows is empty.";
    return grpc::Status(grpc::INVALID_ARGUMENT, "rows is empty.");
  }
  const size_t num_rows = rows.size();

  // Build the request.
  Json::Value request_json;
  TableDataInsertAllRequest request_body(&request_json);
  request_body.set_kind("bigquery#tableDataInsertAllRequest");
  for (size_t row_index = 0; row_index < num_rows; row_index++) {
    Json::Value row_json;
    TableDataInsertAllRequest::TableDataInsertAllRequestRows row(&row_json);
    if (!rows[row_index].row_id.empty()) {
      row.set_insert_id(rows[row_index].row_id);
    }
    if (rows[row_index].values.size() != num_columns) {
      std::ostringstream stream;
      stream << "size of row " << row_index << " is "
             << rows[row_index].values.size()
             << " but num_columns=" << num_columns;
      auto message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INVALID_ARGUMENT, message);
    }
    for (size_t column_index = 0; column_index < num_columns; column_index++) {
      // Note(rudominer) We operate directly on the Json::Value using the
      // lower-layer JsonCPP API here in order to set the "json" property of
      // the row because the higher layer API in the googleapis library,
      // namely "row.mutable_json().put()", was not successfully storing the
      // value. I suspect there is a bug in
      // JsonCppAssociativeArray<JsonCppData>.
      row_json["json"][column_names[column_index]] =
          internal::ToJsonValue(&rows[row_index].values[column_index]);
    }
    request_body.mutable_rows().set(row_index, row);
  }
  std::unique_ptr<TabledataResource_InsertAllMethod> request(
      impl_->bigquery_service_->get_tabledata().NewInsertAllMethod(
          &(impl_->oauth_credential_), project_id, dataset_id, table_id,
          request_body));

  request->mutable_http_request()->mutable_options()->set_timeout_ms(
      1000 * timeout_seconds);

  // Execute the request.
  Json::Value response_json;
  TableDataInsertAllResponse response(&response_json);
  auto status = request->ExecuteAndParseResponse(&response);
  if (status.ok()) {
    return grpc::Status::OK;
  }
  LOG(ERROR) << "Error attempting insert rows: " << status.ToString()
             << " response=|" << response_json.asString() << "|";
  return internal::ToGrpcStatus(status);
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
    return true;
  }
  LOG(ERROR) << "Error attempting get table: " << status.ToString()
             << " response=|" << response_json << "|";
  return false;
}

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt
