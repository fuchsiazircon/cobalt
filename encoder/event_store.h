// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_EVENT_STORE_H_
#define COBALT_ENCODER_EVENT_STORE_H_

#include <memory>
#include <mutex>
#include <vector>

#include "encoder/event_store_internal.pb.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace cobalt {
namespace encoder {

using tensorflow_statusor::StatusOr;
using util::Status;

class EventStore {
  struct EventKey {
    // The name of the metric.
    std::string metric_name;

    // The current day index.
    uint64_t day_index;

    // Generic identifier to distinguish between events that shouldn't be
    // grouped.
    uint64_t identifier;

    EventKey(std::string metric_name, uint64_t day_index = 0,
             uint64_t identifier = 0)
        : metric_name(metric_name),
          day_index(day_index),
          identifier(identifier) {}

    EventKey(const EventKey &) = delete;
    EventKey &operator=(const EventKey &) = delete;
  };

  typedef std::vector<std::unique_ptr<Event>> EventList;

  // Returns a list of EventKeys for all event lists in the store.
  StatusOr<std::vector<std::unique_ptr<EventKey>>> GetKeys();

  // Using the supplied function, take all of the Events in the
  // store that match the EventKey, and compact them into another
  // list of Events to be stored back in the store.
  //
  // This is used to reduce the overall size of the store without
  // removing any actual data.
  Status Compact(const EventKey &event_key,
                 std::function<EventList(EventList)>);

  // Removes all of the events that match the specified EventKey. This should
  // only be used if the events are about to be converted into observations and
  // placed into the ObservationStore.
  StatusOr<EventList> Take(const EventKey &event_key);

  // Appends an Event to the event store with the specified EventKey. If there
  // is currently no list, it will create one.
  Status Append(const EventKey &event_key, std::unique_ptr<Event> event);

  // Delete the entire list of events for the specified EventKey.
  Status Delete(const EventKey &event_key);

  EventStore(const EventStore &) = delete;
  EventStore &operator=(const EventStore &) = delete;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_EVENT_STORE_H_
