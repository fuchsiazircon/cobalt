// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/clearcut/logger.h"
#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/tensorflow_statusor/status_macros.h"

namespace clearcut {

using cobalt::util::StatusCode;

ClearcutLogger::ClearcutLogger(const std::string& url,
                               std::unique_ptr<HTTPClient> client)
    : url_(url),
      client_(std::move(client)),
      pause_uploads_until_(std::chrono::steady_clock::now()) {}

Status ClearcutLogger::AddEvent(int32_t log_source,
                                std::unique_ptr<LogEvent> e) {
  store_.AddEvent(log_source, std::move(e));

  return Status::OK;
}

Status ClearcutLogger::UploadEvents(int32_t log_source) {
  if (std::chrono::steady_clock::now() < pause_uploads_until_) {
    return Status(
        StatusCode::RESOURCE_EXHAUSTED,
        "Uploads are currently paused at the request of the clearcut server");
  }

  std::unique_ptr<LogRequest> log_request;
  CB_ASSIGN_OR_RETURN(log_request, store_.GetEvents(log_source));

  HTTPRequest request = {.url = url_};
  log_request->SerializeToString(&request.body);
  auto response_future = client_->Post(request);
  response_future.wait();
  auto response_or = response_future.get();
  if (!response_or.ok()) {
    return response_or.status();
  }

  auto response = response_or.ConsumeValueOrDie();
  LogResponse log_response;
  if (!log_response.ParseFromString(response.response)) {
    return Status(StatusCode::INTERNAL,
                  "Unable to parse response from clearcut server");
  }

  if (log_response.next_request_wait_millis() != -1) {
    pause_uploads_until_ =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(log_response.next_request_wait_millis());
  }

  return Status::OK;
}

}  // namespace clearcut
