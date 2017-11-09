// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/http/http_util.h"

#include <fstream>
#include <memory>
#include <string>

#include "glog/logging.h"
#include "third_party/gflags/include/gflags/gflags.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "third_party/google_api_cpp_client/service_apis/storage/google/storage_api/storage_api.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/auth/oauth2_authorization.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/auth/oauth2_service_authorization.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/data/data_reader.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/data/openssl_codec.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/transport/curl_http_transport.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/transport/http_authorization.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/transport/http_transport.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/transport/http_request_batch.h"
#include "third_party/google_api_cpp_client/src/googleapis/client/util/status.h"
#include "third_party/google_api_cpp_client/src/googleapis/strings/strcat.h"

using google_storage_api::StorageService;
using googleapis::client::HttpTransport;
using googleapis::client::HttpTransportLayerConfig;
using googleapis::client::OAuth2Credential;
using googleapis::client::OAuth2ServiceAccountFlow;
using googleapis::client::OpenSslCodecFactory;
using googleapis::client::StatusInvalidArgument;

namespace cobalt {
namespace util {
namespace http {

TEST(HttpUtilTest, Foo) {
  OAuth2Credential credential_;
  std::unique_ptr<StorageService> storage_;
  std::unique_ptr<OAuth2ServiceAccountFlow> flow_;
  std::unique_ptr<HttpTransportLayerConfig> config_;

  googleapis::util::Status status;
  config_.reset(new HttpTransportLayerConfig);
  googleapis::client::HttpTransportFactory* factory =
      new googleapis::client::CurlHttpTransportFactory(config_.get());
  config_->ResetDefaultTransportFactory(factory);
  config_->mutable_default_transport_options()->set_cacerts_path("/home/rudominer/cobalt/src/third_party/grpc/etc/roots.pem");

  // Set up OAuth 2.0 flow for a service account.
  flow_.reset(new googleapis::client::OAuth2ServiceAccountFlow(
      config_->NewDefaultTransportOrDie()));
  // Load the the contents of the service_account.json into a string.
  std::string json(std::istreambuf_iterator<char>(std::ifstream("/home/rudominer/Desktop/fuchsia-cobalt-testing-d55ad4adb472.json").rdbuf()),
              std::istreambuf_iterator<char>());
  // Initialize the flow with the contents of service_account.json.
  flow_->InitFromJson(json);
  // Tell the flow exactly which scopes (priveleges) we need.
  flow_->set_default_scopes(StorageService::SCOPES::DEVSTORAGE_READ_ONLY);

  storage_.reset(new StorageService(config_->NewDefaultTransportOrDie()));

  // Connect the credential passed to ListBuckets() with the AuthFlow
  // constructed in Startup().
  credential_.set_flow(flow_.get());
  // Construct the request.
  google_storage_api::BucketsResource_ListMethod request(
      storage_.get(), &credential_, flow_->project_id());
  Json::Value value;
  google_storage_api::Buckets buckets(&value);
  // Execute the request.
  status = request.ExecuteAndParseResponse(&buckets);
  if (!status.ok()) {
    std::cout << "Could not list buckets: " << status.error_message()
              << std::endl;
  }
  for (auto bucket: buckets.get_items()) {
    std::cout << bucket.get_self_link() << std::endl;
  }
}

}  // namespace http
}  // namespace util
}  // namespace cobalt

int main(int argc, char** argv) {
   ::testing::InitGoogleTest(&argc, argv);
  google::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);
  return RUN_ALL_TESTS();
}
