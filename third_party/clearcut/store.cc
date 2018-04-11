// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <algorithm>

#include "third_party/clearcut/store.h"

namespace clearcut {

using cobalt::util::Status;
using cobalt::util::StatusCode;

ClearcutStore::ClearcutStore() {}

void ClearcutStore::AddEvent(int32_t log_source, std::unique_ptr<LogEvent> e) {
  if (log_requests_.find(log_source) == log_requests_.end()) {
    auto new_request = std::make_unique<LogRequest>();
    new_request->mutable_client_info()->set_client_type(20);
    new_request->set_log_source(log_source);
    log_requests_[log_source] = std::move(new_request);
  }

  time_ = std::max(time_, e->event_time_ms());
  uptime_ = std::max(uptime_, e->event_uptime_ms());
  log_requests_[log_source]->mutable_log_event()->AddAllocated(e.release());
}

StatusOr<std::unique_ptr<LogRequest>> ClearcutStore::GetEvents(
    int32_t log_source) {
  if (log_requests_.find(log_source) == log_requests_.end()) {
    return Status(StatusCode::NOT_FOUND,
                  "Requested log source not present in the store");
  }
  std::unique_ptr<LogRequest> events = std::move(log_requests_.at(log_source));
  log_requests_.erase(log_source);

  events->set_request_time_ms(time_);
  events->set_request_uptime_ms(uptime_);
  return events;
}

}  // namespace clearcut
