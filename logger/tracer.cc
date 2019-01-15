// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/tracer.h"

#include "./logging.h"

namespace cobalt {
namespace logger {

Tracer::Tracer() {}

void Tracer::StartTrace(uint32_t customer_id, uint32_t project_id,
                        uint32_t metric_id) {
  state_.lock()->active_traces.insert(
      std::make_tuple(customer_id, project_id, metric_id));
}

void Tracer::StopTrace(uint32_t customer_id, uint32_t project_id,
                       uint32_t metric_id) {
  state_.lock()->active_traces.erase(
      std::make_tuple(customer_id, project_id, metric_id));
}

bool Tracer::ShouldTrace(uint32_t customer_id, uint32_t project_id,
                         uint32_t metric_id) {
  auto locked = state_.const_lock();
  auto search = locked->active_traces.find(
      std::make_tuple(customer_id, project_id, metric_id));

  return search != locked->active_traces.end();
}

bool Tracer::ShouldTrace(EventRecord* event_record) {
  return ShouldTrace(event_record->metric->customer_id(),
                     event_record->metric->project_id(),
                     event_record->metric->id());
}

void Tracer::TraceLogFailure(const Status& status, EventRecord* event_record,
                             const ReportDefinition& report) {
  if (!ShouldTrace(event_record)) {
    return;
  }

  LOG(ERROR) << "[COBALT_TRACE] Saw error while trying to log metric ("
             << event_record->metric->customer_id() << ", "
             << event_record->metric->project_id() << ", "
             << event_record->metric->metric_name() << "): " << status;
  LOG(ERROR) << "[COBALT_TRACE] While trying to send report: "
             << report.report_name();
}

void Tracer::TraceLogSuccess(EventRecord* event_record) {
  if (!ShouldTrace(event_record)) {
    return;
  }

  LOG(WARNING) << "[COBALT_TRACE] Successfully logged metric: ("
               << event_record->metric->customer_id() << ", "
               << event_record->metric->project_id() << ", "
               << event_record->metric->metric_name() << ")";
}

}  // namespace logger
}  // namespace cobalt
