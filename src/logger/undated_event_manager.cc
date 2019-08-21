#include <memory>

// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>

#include <google/protobuf/stubs/map_util.h>
#include <src/lib/util/clock.h>

#include "src/logger/event_loggers.h"
#include "src/logger/event_record.h"
#include "src/logger/undated_event_manager.h"
#include "src/registry/id.h"
#include "src/registry/metric_definition.pb.h"

namespace cobalt {
namespace logger {

const int kMaxSavedEventRecords = 10;

UndatedEventManager::UndatedEventManager(const Encoder* encoder, EventAggregator* event_aggregator,
                                         ObservationWriter* observation_writer,
                                         encoder::SystemDataInterface* system_data,
                                         util::SteadyClockInterface* steady_clock)
    : encoder_(encoder),
      event_aggregator_(event_aggregator),
      observation_writer_(observation_writer),
      system_data_(system_data),
      saved_records_(std::deque<std::unique_ptr<SavedEventRecord>>()) {
  CHECK(encoder_);
  CHECK(event_aggregator_);
  CHECK(observation_writer_);
  if (steady_clock) {
    steady_clock_ = steady_clock;
  } else {
    local_steady_clock_ = std::make_unique<util::SteadyClock>();
    steady_clock_ = local_steady_clock_.get();
  }
  // Use a no-op internal metrics tracker until we are provided an internal logger in
  // SetInternalLogger.
  internal_metrics_ = std::make_unique<NoOpInternalMetrics>();
}

Status UndatedEventManager::SetInternalLogger(LoggerInterface* internal_logger) {
  internal_metrics_ = std::make_unique<InternalMetricsImpl>(internal_logger);
  return Status::kOK;
}

Status UndatedEventManager::UpdateProjects(const ProjectContext& project_context) {
  auto id = std::make_pair(project_context.project().customer_id(),
                           project_context.project().project_id());
  google::protobuf::InsertIfNotPresent(&project_contexts_, id, &project_context);
  return Status::kOK;
}

Status UndatedEventManager::Save(std::unique_ptr<EventRecord> event_record) {
  std::unique_ptr<SavedEventRecord> dropped_record = nullptr;

  auto id = std::make_pair(event_record->metric->customer_id(), event_record->metric->project_id());
  const ProjectContext* project_context = google::protobuf::FindPtrOrNull(project_contexts_, id);

  if (project_context == nullptr) {
    LOG(ERROR) << "Failed to find a project context for event of metric "
               << event_record->metric->metric_name();
    return Status::kInvalidArguments;
  }

  // Save event record.
  std::unique_ptr<SavedEventRecord> saved_record = std::make_unique<SavedEventRecord>(
      SavedEventRecord{steady_clock_->now(), project_context, std::move(event_record)});
  {
    absl::MutexLock lock(&saved_records_mutex_);
    if (saved_records_.size() >= kMaxSavedEventRecords) {
      dropped_record = std::move(saved_records_.front());
      saved_records_.pop();
    }
    saved_records_.push(std::move(saved_record));
  }

  // Record that we saved a record due to clock inaccuracy.
  // TODO: does the internal logger also use an UndatedEventManager? If so, how do we avoid an
  // infinite loop here? Do we need to drop internal log events until the clock is accurate and not
  // use an UndatedEventManager? internal_metrics_->EventDelayed();

  if (dropped_record != nullptr) {
    // Record that we dropped an event.
    // TODO: does the internal logger also use an UndatedEventManager? If so, how do we avoid an
    // infinite loop here when the saved record limit is reached? Do we need to pause internal
    // logging when that occurs?
    // internal_metrics_->EventsDropped(dropped_record->event_record->metric->id());
  }

  return Status::kOK;
}

Status UndatedEventManager::Flush(util::SystemClockInterface* system_clock) {
  // Lock for the entire flush process. This could take a while, but there
  // should no longer be incoming records to save as the clock is now accurate.
  absl::MutexLock lock(&saved_records_mutex_);

  // Get reference times that will be used to convert the saved event record's monotonic time to a
  // system time.
  std::chrono::system_clock::time_point reference_system_time = system_clock->now();
  std::chrono::steady_clock::time_point reference_steady_time = steady_clock_->now();
  std::chrono::system_clock::time_point event_timestamp;
  std::unique_ptr<SavedEventRecord> saved_record;

  // For each saved event record:
  // Create appropriate EventLogger class.
  // Log the saved event.
  while (!saved_records_.empty()) {
    saved_record = std::move(saved_records_.front());
    saved_records_.pop();

    // Convert the recorded monotonic time to a system time.
    event_timestamp =
        reference_system_time - std::chrono::duration_cast<std::chrono::seconds>(
                                    reference_steady_time - saved_record->monotonic_time);

    auto event_logger = internal::EventLogger::Create(
        saved_record->event_record->metric->metric_type(), saved_record->project_context, encoder_,
        event_aggregator_, observation_writer_, system_data_);

    if (event_logger == nullptr) {
      LOG(ERROR) << "Failed to process a metric type of "
                 << saved_record->event_record->metric->metric_type();
      // Record that we failed to process a metric type.
      // internal_metrics_->EventOfUnknownType(saved_record->event_record->metric->metric_type());
    } else {
      event_logger->Log(std::move(saved_record->event_record), event_timestamp);
    }
  }

  return Status::kOK;
}

}  // namespace logger
}  // namespace cobalt
