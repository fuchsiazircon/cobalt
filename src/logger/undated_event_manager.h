// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOGGER_UNDATED_EVENT_MANAGER_H_
#define COBALT_SRC_LOGGER_UNDATED_EVENT_MANAGER_H_

#include <queue>
#include <string>

#include "absl/synchronization/mutex.h"
#include "src/lib/util/clock.h"
#include "src/logger/encoder.h"
#include "src/logger/event_aggregator.h"
#include "src/logger/internal_metrics.h"
#include "src/logger/logger_interface.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context.h"
#include "src/logger/status.h"

namespace cobalt::logger {

// A container for an EventRecord and the time/context when it was logged.
struct SavedEventRecord {
  // The steady clock time when the event occurred.
  const std::chrono::steady_clock::time_point monotonic_time;
  // A pointer to the Cobalt metric and report registry data for the event.
  const ProjectContext* project_context;
  // The event that occurred.
  std::unique_ptr<EventRecord> event_record;
};

constexpr size_t kDefaultMaxSavedEventMemory = 1024 * 1024;

// UndatedEventManager manages events without timestamps while the clock in inaccurate.
//
// While the system clock is unreliable, Cobalt Loggers will pass incoming Events to the
// UndatedEventManager for interim storage. No locally aggregated observations will be generated
// during this time. Buffered events will be stored in memory with the monotonic (steady) time they
// occurred at, and dropped if a reboot occurs before a clock sync or if a storage quota is reached.
//
// When the UndatedEventManager is notified that the system clock is reliable, it will use the
// current offset between the (now accurate) system clock and the monotonic (steady) clock to assign
// a date to each buffered event. The events will then moved back into the main logging path, to be
// either aggregated on-device or formed into observations.
//
// There should be one instance of UndatedEventManager across all Loggers.
class UndatedEventManager {
 public:
  // Constructor
  //
  // The non-optional parameters are needed to be able to construct EventLoggers.
  // See the EventLogger constructor for their use.
  //
  // |max_saved_event_memory| The maximum amount of memory to use to save events. When this limit is
  // reached, old events are dropped to make room for new events.
  //
  // |steady_clock| An optional steady clock to use to record the monotonic time of saved events.
  // Primarily for testing.
  UndatedEventManager(const Encoder* encoder, EventAggregator* event_aggregator,
                      ObservationWriter* observation_writer,
                      encoder::SystemDataInterface* system_data,
                      size_t max_saved_event_memory = kDefaultMaxSavedEventMemory);

  // Updates the UndatedEventManager's view of the Cobalt metric and report
  // registry.
  //
  // This method may be called multiple times during the UndatedEventManager's
  // lifetime. If the UndatedEventManager is provided with a report whose tuple
  // (customer ID, project ID) matches that of a previously provided project context,
  // then the new context is ignored, even if other properties of the Customer or
  // Project differ from those of the existing context.
  Status UpdateProjects(const ProjectContext& project_context);

  // Saves the fact that an event has occurred.
  //
  // |event_record| The event that occurred.
  Status Save(std::unique_ptr<EventRecord> event_record);

  // Flush all the saved events now that the system clock is accurate.
  //
  // |system_clock| The system clock that can now be used to log events.
  // |internal_logger| The Logger instance used to send metrics about Cobalt to Cobalt.
  Status Flush(util::SystemClockInterface* system_clock, LoggerInterface* internal_logger);

  // Get the current number of events that are being saved.
  int NumSavedEvents();

 private:
  friend class UndatedEventManagerTest;  // for testing

  void SetSteadyClock(util::SteadyClockInterface* steady_clock) {
    steady_clock_.reset(steady_clock);
  }

  // Used only to construct EventLogger instances.
  const Encoder* encoder_;
  EventAggregator* event_aggregator_;
  const ObservationWriter* observation_writer_;
  const encoder::SystemDataInterface* system_data_;

  // A monotonic (steady) clock for tracking event time when the system clock is inaccurate.
  std::unique_ptr<util::SteadyClockInterface> steady_clock_;

  // Mapping of identifiers of ProjectContexts to the saved view of ProjectContext pointers.
  // The ProjectContext objects are not owned by the UndatedEventManager.
  std::map<std::pair<uint32_t, uint32_t>, const ProjectContext*> project_contexts_;

  // FIFO queue of SavedEventRecords to process once the clock is accurate.
  std::queue<std::unique_ptr<SavedEventRecord>> saved_records_;
  mutable absl::Mutex saved_records_mutex_;  // Guards saved_records_.

  // Total bytes of memory currently stored in event records in |saved_records_|.
  size_t saved_records_size_ = 0;
  size_t max_saved_event_memory_;

  // Mapping of identifiers of ProjectContexts to the stats for them.
  std::map<std::pair<uint32_t, uint32_t>, int64_t> num_events_cached_;
  std::map<std::pair<uint32_t, uint32_t>, int64_t> num_events_dropped_;
};

}  // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_UNDATED_EVENT_MANAGER_H_
