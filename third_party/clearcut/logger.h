// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_CLEARCUT_LOGGER_H_
#define THIRD_PARTY_CLEARCUT_LOGGER_H_

#include <chrono>
#include <memory>
#include <vector>

#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/clearcut/http_client.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace clearcut {

// A ClearcutLogger sends events to clearcut using a HTTPClient that will either
// be using the fuchsia HTTP backend or something else like Curl.
class ClearcutLogger {
 public:
  ClearcutLogger(const std::string &url, std::unique_ptr<HTTPClient> client);

  // Uploads the CLEARCUT_DEMO event to clearcut, and returns a util::Status
  // with the status of the request. This is synchronous since we will be
  // running the uploading in either its own process or its own thread.
  Status UploadClearcutDemoEvent(int32_t event_code);

  // Uploads a group of LogEvents to clearcut. All events must share a
  // log_source.
  Status UploadEvents(int32_t log_source,
                      std::vector<std::unique_ptr<LogEvent>> &events);

 private:
  std::string url_;
  std::unique_ptr<HTTPClient> client_;
  std::chrono::time_point<std::chrono::system_clock> pause_uploads_until_;
};

}  // namespace clearcut

#endif  // THIRD_PARTY_CLEARCUT_LOGGER_H_
