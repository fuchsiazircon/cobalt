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

const int kMaxSavedEventRecords = 10;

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
  // |steady_clock| An optional steady clock to use to record the monotonic time of saved events.
  // Primarily for testing.
  UndatedEventManager(const Encoder* encoder, EventAggregator* event_aggregator,
                      ObservationWriter* observation_writer,
                      encoder::SystemDataInterface* system_data,
                      util::SteadyClockInterface* steady_clock = nullptr);

  // Set the instance of LoggerInterface, used internally by the  UndatedEventManager
  // to send metrics about Cobalt to Cobalt. If this is not called, no such
  // internal logging will be performed by this UndatedEventManager.
  Status SetInternalLogger(LoggerInterface* internal_logger);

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
  Status Flush(util::SystemClockInterface* system_clock);

  // Get the current number of events that are being saved.
  int NumSavedEvents();

 private:
  friend class UndatedEventManagerTest;  // for testing

  // Used only to construct EventLogger instances.
  const Encoder* encoder_;
  EventAggregator* event_aggregator_;
  const ObservationWriter* observation_writer_;
  const encoder::SystemDataInterface* system_data_;

  // Used for internal logging of metrics about Cobalt. May be a no-op version if SetInternalLogger
  // has not been called.
  std::unique_ptr<InternalMetrics> internal_metrics_;

  // The unowned monotonic (steady) clock that was passed in the constructor or created locally.
  // This is always set.
  util::SteadyClockInterface* steady_clock_;
  // A locally created monotonic (steady) clock, only set if one was not passed in the constructor.
  std::unique_ptr<util::SteadyClock> local_steady_clock_;

  // Mapping of identifiers of ProjectContexts to the saved view of ProjectContext pointers.
  std::map<std::pair<uint32_t, uint32_t>, const ProjectContext*> project_contexts_;

  // FIFO queue of SavedEventRecords to process once the clock is accurate.
  std::queue<std::unique_ptr<SavedEventRecord>> saved_records_;
  mutable absl::Mutex saved_records_mutex_;  // Guards saved_records_.
};

}  // namespace cobalt::logger

#endif  // COBALT_SRC_LOGGER_UNDATED_EVENT_MANAGER_H_
