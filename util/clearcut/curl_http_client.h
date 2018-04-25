// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_
#define COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_

#include <curl/curl.h>

#include "third_party/clearcut/http_client.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace util {
namespace clearcut {

using ::clearcut::HTTPClient;
using ::clearcut::HTTPRequest;
using ::clearcut::HTTPResponse;
using tensorflow_statusor::StatusOr;

class CurlHandle {
 public:
  ~CurlHandle();

  template <class Param>
  util::Status Setopt(CURLoption option, Param parameter);

  static StatusOr<CurlHandle> Init();

  StatusOr<HTTPResponse> Post(std::string url, std::string body);

 private:
  CurlHandle();

  static size_t WriteResponseData(char *ptr, size_t size, size_t nmemb,
                                  void *userdata);

  char errbuf_[CURL_ERROR_SIZE];
  std::string response_body_;
  CURL *handle_;
};

class CurlHTTPClient : public clearcut::HTTPClient {
 public:
  CurlHTTPClient();

  std::future<StatusOr<clearcut::HTTPResponse>> Post(
      clearcut::HTTPRequest request, int64_t timeout_ms);
};

}  // namespace clearcut
}  // namespace util
}  // namespace cobalt

#endif  // COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_
