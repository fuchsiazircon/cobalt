// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace clearcut {

using cobalt::util::Status;
using tensorflow_statusor::StatusOr;

struct HTTPResponse {
  std::string response;
  Status status;
};

struct HTTPRequest {
  std::string body;
};

class HTTPClient {
 public:
  virtual StatusOr<HTTPResponse> Post(HTTPRequest request) = 0;

  virtual ~HTTPClient() = default;
};

}  // namespace clearcut
