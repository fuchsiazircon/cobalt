// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_HTTP_HTTP_UTIL_H_
#define COBALT_UTIL_HTTP_HTTP_UTIL_H_

#include <memory>
#include <string>
#include <vector>

#include "grpc++/grpc++.h"
#include "third_party/curl/include/curl/curl.h"

namespace cobalt {
namespace util {
namespace http {

class HttpUtil {
 public:
  HttpUtil();
  ~HttpUtil();

  grpc::Status PostText(const std::string& url, const std::string& data);

 private:
  CURL* curl_;

  grpc::Status SetStringOpt(CURLoption option, const std::string& value);
  grpc::Status SetOpt(CURLoption option, void* value);
};

}  // namespace http
}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_HTTP_HTTP_UTIL_H_
