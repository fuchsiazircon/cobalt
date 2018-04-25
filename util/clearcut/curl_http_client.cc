// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/clearcut/curl_http_client.h"
#include <iostream>

namespace cobalt {
namespace util {
namespace clearcut {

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

template <class Param>
Status Setopt(CURL *handle, CURLoption option, Param parameter,
              const char *errbuf) {
  auto res = curl_easy_setopt(handle, option, parameter);
  if (res != CURLE_OK) {
    return CURLCodeToStatus(res, errbuf);
  }
  return Status::OK;
}

}  // namespace

CurlHandle::CurlHandle() : handle_(curl_easy_init()) {
  Setopt(CURLOPT_ERRORBUFFER, errbuf_);
}
CurlHandle::~CurlHandle() { curl_easy_cleanup(handle_); }

StatusOr<CurlHandle> CurlHandle::Init() {
  CurlHandle handle;
  if (!handle.handle_) {
    return Status(StatusCode::INTERNAL, "curl_easy_init() returned nullptr");
  }
  TRY(handle.Setopt(CURLOPT_WRITEDATA, &handle.response_body_));
  TRY(handle.Setopt(CURLOPT_WRITEFUNCTION, CurlHandle::WriteResponseData));
  return handle;
}

size_t CurlHandle::WriteResponseData(char *ptr, size_t size, size_t nmemb,
                                     void *userdata) {
  ((std::string *)userdata)->append((char *)ptr, size * nmemb);
  return size * nmemb;
}

template <class Param>
Status CurlHandle::Setopt(CURLoption option, Param parameter) {
  auto res = curl_easy_setopt(handle_, option, parameter);
  if (res != CURLE_OK) {
    return CURLCodeToStatus(res, errbuf_);
  }
  return Status::OK;
}

StatusOr<HTTPResponse> CurlHandle::Post(std::string url, std::string body) {
  TRY(Setopt(CURLOPT_URL, url.c_str()));
  TRY(Setopt(CURLOPT_POSTFIELDS, body.c_str()));
  auto result = curl_easy_perform(handle_);

  switch (result) {
    case CURLE_OK:
      return HTTPResponse{
          .response = response_body_,
          .status = Status::OK,
      };
    case CURLE_OPERATION_TIMEDOUT:
      return Status(StatusCode::DEADLINE_EXCEEDED, "Post request timed out.");
    default:
      return CURLCodeToStatus(result, errbuf_);
  }
}

CurlHTTPClient::CurlHTTPClient() : HTTPClient() {
  curl_global_init(CURL_GLOBAL_ALL);
}

std::future<StatusOr<HTTPResponse>> CurlHTTPClient::Post(HTTPRequest request,
                                                         int64_t timeout_ms) {
  return std::async(std::launch::async, [=]() -> StatusOr<HTTPResponse> {
    auto handle_or = CurlHandle::Init();
    if (!handle_or.ok()) {
      return handle_or.status();
    }
    CurlHandle handle = handle_or.ConsumeValueOrDie();
    if (timeout_ms > 0) {
      TRY(handle.Setopt(CURLOPT_TIMEOUT_MS, timeout_ms));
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
      TRY(handle.Setopt(CURLOPT_HTTPHEADER, headers));
    }
    return handle.Post(request.url, request.body);
  });
}

}  // namespace clearcut
}  // namespace util
}  // namespace cobalt
