// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/tracer.h"

#include "./logging.h"

namespace cobalt {
namespace logger {

Tracer::Tracer() {}

void Tracer::StartTrace(uint32_t customer_id, uint32_t project_id,
                        uint32_t metric_id, TraceCallback cb) {
  state_.lock()->active_traces.insert(
      {std::make_tuple(customer_id, project_id, metric_id), cb});
}

void Tracer::StopTrace(uint32_t customer_id, uint32_t project_id,
                       uint32_t metric_id) {
  state_.lock()->active_traces.erase(
      std::make_tuple(customer_id, project_id, metric_id));
}

std::optional<Tracer::TraceCallback> Tracer::GetTrace(
    const util::ProtectedFields<Tracer::TracerState>::ConstLockedFieldsPtr&
        locked,
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id) {
  auto search = locked->active_traces.find(
      std::make_tuple(customer_id, project_id, metric_id));

  if (search != locked->active_traces.end()) {
    return search->second;
  } else {
    return std::nullopt;
  }
}

std::optional<Tracer::TraceCallback> Tracer::GetTrace(
    const util::ProtectedFields<Tracer::TracerState>::ConstLockedFieldsPtr&
        locked,
    EventRecord* event_record) {
  return GetTrace(locked, event_record->metric->customer_id(),
                  event_record->metric->project_id(),
                  event_record->metric->id());
}

void Tracer::TraceLogFailure(const Status& status, EventRecord* event_record,
                             const ReportDefinition& report) {
  auto locked = state_.const_lock();

  if (auto cb = GetTrace(locked, event_record)) {
    std::stringstream ss;
    ss << "Saw error while trying to log metric ("
       << event_record->metric->customer_id() << ", "
       << event_record->metric->project_id() << ", "
       << event_record->metric->metric_name() << "): " << status << std::endl;
    ss << "While trying to send report: " << report.report_name();

    (*cb)(ss.str());
  }
}

void Tracer::TraceLogSuccess(EventRecord* event_record) {
  auto locked = state_.const_lock();

  if (auto cb = GetTrace(locked, event_record)) {
    std::stringstream ss;
    ss << "Successfully logged metric: (" << event_record->metric->customer_id()
       << ", " << event_record->metric->project_id() << ", "
       << event_record->metric->metric_name() << ")";

    (*cb)(ss.str());
  }
}

void Tracer::TraceUploadOccurred() {
  auto locked = state_.const_lock();
  std::stringstream ss;
  ss << "An upload occurred. (Note: this does not necessarily mean that the "
        "metric you are tracing has been uploaded, but if several of these "
        "occur, you can be fairly certain that it has occurred)";
  for (const auto& entry : locked->active_traces) {
    (entry.second)(ss.str());
  }
}

}  // namespace logger
}  // namespace cobalt
