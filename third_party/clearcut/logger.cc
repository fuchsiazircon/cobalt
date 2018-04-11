// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/clearcut/logger.h"
#include "third_party/clearcut/clearcut.pb.h"

namespace clearcut {

using cobalt::util::StatusCode;

static const int32_t kClearcutDemoSource = 177;

Timestamps::Timestamps(std::chrono::steady_clock::time_point start_time) {
  auto now = std::chrono::steady_clock::now();
  auto uptime = now - start_time;
  auto now_duration = now.time_since_epoch();

  now_ = std::chrono::duration_cast<std::chrono::milliseconds>(now_duration)
             .count();
  uptime_ =
      std::chrono::duration_cast<std::chrono::milliseconds>(uptime).count();
}

ClearcutLogger::ClearcutLogger(const std::string& url,
                               std::unique_ptr<HTTPClient> client)
    : url_(url),
      client_(std::move(client)),
      start_time_(std::chrono::steady_clock::now()),
      pause_uploads_until_(std::chrono::steady_clock::now()) {}

std::unique_ptr<LogEvent> ClearcutLogger::MakeEvent() {
  auto e = std::make_unique<LogEvent>();
  Timestamps times(start_time_);
  e->set_event_time_ms(times.now());
  e->set_event_uptime_ms(times.uptime());

  return e;
}

Status ClearcutLogger::UploadClearcutDemoEvent(int32_t event_code) {
  std::vector<std::unique_ptr<LogEvent>> events;
  auto e = MakeEvent();
  e->set_event_code(event_code);
  events.push_back(std::move(e));

  return UploadEvents(kClearcutDemoSource, events);
}

Status ClearcutLogger::UploadEvents(
    int32_t log_source, std::vector<std::unique_ptr<LogEvent>>& events) {
  if (std::chrono::steady_clock::now() < pause_uploads_until_) {
    return Status(
        StatusCode::RESOURCE_EXHAUSTED,
        "Uploads are currently paused at the request of the clearcut server");
  }

  Timestamps times(start_time_);
  LogRequest log_request;
  log_request.mutable_client_info()->set_client_type(20);
  log_request.set_log_source(log_source);
  log_request.set_request_time_ms(times.now());
  log_request.set_request_uptime_ms(times.uptime());

  auto ev = log_request.mutable_log_event();
  for (auto& event : events) {
    ev->AddAllocated(event.release());
  }

  HTTPRequest request = {.url = url_};
  log_request.SerializeToString(&request.body);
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
