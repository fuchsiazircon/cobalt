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
                               std::unique_ptr<HTTPClient> client)
    : url_(url),
      client_(std::move(client)),
      pause_uploads_until_(std::chrono::steady_clock::now()) {}

Status ClearcutLogger::AddEvent(int32_t log_source,
                                std::unique_ptr<LogEvent> e) {
  store_.AddEvent(log_source, std::move(e));

  return Status::OK;
}

Status ClearcutLogger::UploadEventsSync(LogRequest* log_request,
                                        int32_t max_retries) {
  auto response_future = UploadEvents(log_request, max_retries);
  response_future.wait();
  return response_future.get();
}

std::future<Status> ClearcutLogger::UploadEvents(LogRequest* log_request,
                                                 int32_t max_retries) {
  return std::async(std::launch::async, [=]() mutable {
    Status response;
    int32_t i = 0;
    while (true) {
      i++;
      auto result_future = TryUploadEvents(log_request);
      result_future.wait();
      response = result_future.get();
      if (response.ok() || i == max_retries) {
        return response;
      }
      std::this_thread::sleep_for(
          std::chrono::milliseconds((int64_t)(pow(2, i) * 250)));
    }
    return response;
  });
}

std::future<Status> ClearcutLogger::TryUploadEvents(LogRequest* log_request) {
  return std::async(std::launch::async, [=]() mutable {
    if (std::chrono::steady_clock::now() < pause_uploads_until_) {
      return Status(StatusCode::RESOURCE_EXHAUSTED,
                    "Uploads are currently paused at the request of the "
                    "clearcut server");
    }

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
  });
}

}  // namespace clearcut
