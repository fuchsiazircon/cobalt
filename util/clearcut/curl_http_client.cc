// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/clearcut/curl_http_client.h"
#include <iostream>

namespace cobalt {

using clearcut::HTTPClient;
using clearcut::HTTPRequest;
using clearcut::HTTPResponse;
using util::Status;
using util::StatusCode;

namespace {

Status CURLCodeToStatus(CURLcode code, const char *errbuf) {
  std::string details = "";
  if (strlen(errbuf) != 0) {
    details = errbuf;
  }
  return Status(StatusCode::INTERNAL, curl_easy_strerror(code), details);
}

size_t WriteResponseData(char *ptr, size_t size, size_t nmemb, void *userdata) {
  ((std::string *)userdata)->append((char *)ptr, size * nmemb);
  return size * nmemb;
}

}  // namespace

CurlHTTPClient::CurlHTTPClient() : HTTPClient() {
  curl_global_init(CURL_GLOBAL_ALL);
}

std::future<StatusOr<HTTPResponse>> CurlHTTPClient::Post(HTTPRequest request,
                                                         int64_t timeout_ms) {
  return std::async(std::launch::async, [=]() -> StatusOr<HTTPResponse> {
    std::string body;
    char errbuf[CURL_ERROR_SIZE];
    auto handle = curl_easy_init();
    if (!handle) {
      return Status(StatusCode::INTERNAL, "curl_easy_init() returned nullptr");
    }
    curl_easy_setopt(handle, CURLOPT_ERRORBUFFER, errbuf);
    curl_easy_setopt(handle, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(handle, CURLOPT_POSTFIELDS, request.body.c_str());
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, WriteResponseData);
    if (timeout_ms > 0) {
      curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, timeout_ms);
    }
    if (!request.headers.empty()) {
      struct curl_slist *headers = nullptr;
      for (const auto &header : request.headers) {
        std::string header_str = header.first + ": " + header.second;
        if (header.second == "") {
          header_str = header.first + ";";
        }
        headers = curl_slist_append(headers, header_str.c_str());
      }
      curl_easy_setopt(handle, CURLOPT_HTTPHEADER, headers);
    }
    auto result = curl_easy_perform(handle);
    curl_easy_cleanup(handle);

    switch (result) {
      case CURLE_OK:
        return HTTPResponse{
            .response = body,
            .status = Status::OK,
        };
      case CURLE_OPERATION_TIMEDOUT:
        return Status(StatusCode::DEADLINE_EXCEEDED, "Post request timed out.");
      default:
        return CURLCodeToStatus(result, errbuf);
    }
  });
}

}  // namespace cobalt
