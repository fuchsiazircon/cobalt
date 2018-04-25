// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_
#define COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_

#include <curl/curl.h>

#include "third_party/clearcut/http_client.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {

using tensorflow_statusor::StatusOr;

class CurlHTTPClient : public clearcut::HTTPClient {
 public:
  CurlHTTPClient();

  std::future<StatusOr<clearcut::HTTPResponse>> Post(
      clearcut::HTTPRequest request, int64_t timeout_ms);
};

}  // namespace cobalt

#endif  // COBALT_TOOLS_TEST_APP_CURL_HTTP_CLIENT_H_
