// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/http/http_util.h"

#include <mutex>
#include <sstream>
#include <string>

#include "glog/logging.h"
#include "third_party/curl/include/curl/curl.h"

namespace cobalt {
namespace util {
namespace http {

namespace {
std::once_flag gInitFlag;

void Init() {
  std::call_once(gInitFlag, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

}  // namespace

HttpUtil::HttpUtil() {
  Init();
  curl_ = curl_easy_init();
}

HttpUtil::~HttpUtil() {
  curl_easy_cleanup(curl_);
  curl_ = nullptr;
}

grpc::Status HttpUtil::PostText(const std::string& url, const std::string& data) {
  if (!curl_) {
    return grpc::Status(grpc::INTERNAL, "Could not initialze curl.");
  }

  auto status = SetStringOpt(CURLOPT_URL, url);
  if (!status.ok()) {
    return status;
  }

  status = SetStringOpt(CURLOPT_POSTFIELDS, data);
  if (!status.ok()) {
    return status;
  }

  status = SetOpt(CURLOPT_POSTFIELDSIZE, (void*)data.size());
  if (!status.ok()) {
    return status;
  }

  struct curl_slist* headers = NULL;
  headers = curl_slist_append(headers, "Content-Type: text/csv");
  headers = curl_slist_append(headers, "Authorization: Bearer [YOUR_AUTH_TOKEN]");

  status = SetOpt(CURLOPT_HTTPHEADER, headers);
  if (!status.ok()) {
    return status;
  }

  auto res = curl_easy_perform(curl_);
  curl_slist_free_all(headers);
  if (res != CURLE_OK) {
    std::ostringstream stream;
    stream << "curl failed: " << res;
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }

  return grpc::Status::OK;
}

grpc::Status HttpUtil::SetStringOpt(CURLoption option,
                                    const std::string& value) {
  return SetOpt(option, (void*)value.c_str());
}
grpc::Status HttpUtil::SetOpt(CURLoption option, void* value) {
  auto res = curl_easy_setopt(curl_, option, value);
  if (res != CURLE_OK) {
    std::ostringstream stream;
    stream << "setting curl opt " << option << " returned " << res;
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INTERNAL, message);
  }
  return grpc::Status::OK;
}

}  // namespace http
}  // namespace util
}  // namespace cobalt
