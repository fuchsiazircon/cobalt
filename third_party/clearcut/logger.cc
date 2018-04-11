// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cmath>

#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/clearcut/logger.h"
#include "third_party/tensorflow_statusor/status_macros.h"
#include "unistd.h"

namespace clearcut {

using cobalt::util::Status;
using cobalt::util::StatusCode;

ClearcutLogger::ClearcutLogger(const std::string& url,
                               std::unique_ptr<HTTPClient> client,
                               int64_t timeout)
    : url_(url),
      client_(std::move(client)),
      upload_timeout_(timeout),
      fields_({
          .pause_uploads_until_ =
              std::chrono::steady_clock::now()  // Set this to now() so that we
                                                // can immediately upload.
      }) {}

Status ClearcutLogger::UploadEventsSync(LogRequest* log_request,
                                        int32_t max_retries) {
  auto response_future = UploadEvents(log_request, max_retries);
  response_future.wait();
  return response_future.get();
}

std::future<Status> ClearcutLogger::UploadEvents(LogRequest* log_request,
                                                 int32_t max_retries) {
  return std::async(std::launch::async, [=]() mutable {
    int32_t i = 0;
    auto backoff = std::chrono::milliseconds(250);
    while (true) {
      auto result_future = TryUploadEvents(log_request);
      result_future.wait();
      Status response = result_future.get();
      if (response.ok() || ++i == max_retries) {
        return response;
      }
      // Exponential backoff.
      std::this_thread::sleep_for(backoff);
      backoff *= 2;
    }
  });
}

std::future<Status> ClearcutLogger::TryUploadEvents(LogRequest* log_request) {
  return std::async(std::launch::async, [=]() mutable {
    if (std::chrono::steady_clock::now() <
        fields_.lock()->fields->pause_uploads_until_) {
      return Status(StatusCode::RESOURCE_EXHAUSTED,
                    "Uploads are currently paused at the request of the "
                    "clearcut server");
    }

    HTTPRequest request = {.url = url_};
    log_request->SerializeToString(&request.body);
    auto response_future = client_->Post(request, upload_timeout_);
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
      fields_.lock()->fields->pause_uploads_until_ =
          std::chrono::steady_clock::now() +
          std::chrono::milliseconds(log_response.next_request_wait_millis());
    }

    return Status::OK;
  });
}

}  // namespace clearcut
