#include <utility>

// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_EVENT_RECORD_H_
#define COBALT_SRC_LOGGER_EVENT_RECORD_H_

#include <memory>

#include "src/pb/event.pb.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt::logger {

// A container for an Event proto message and the MetricDefinition for which
// that Event should be logged.
class EventRecord {
 public:
  EventRecord(std::shared_ptr<const ProjectContext> project_context, uint32_t metric_id)
      : project_context_(std::move(project_context)), event_(std::make_unique<Event>()) {
    metric_ = project_context_->GetMetric(metric_id);
  }
  ~EventRecord() = default;
  [[nodiscard]] const std::shared_ptr<const ProjectContext>& GetProjectContext() const {
    return project_context_;
  }
  [[nodiscard]] const MetricDefinition* GetMetric() const { return metric_; }
  [[nodiscard]] const std::unique_ptr<Event>& GetEvent() const { return event_; }

 private:
  const std::shared_ptr<const ProjectContext> project_context_;
  const MetricDefinition* metric_;
  const std::unique_ptr<Event> event_;
};

}  // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_EVENT_RECORD_H_
