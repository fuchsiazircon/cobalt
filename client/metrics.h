// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file contains a library to be used by users of Cobalt in order to
// collect metrics at a high frequency. The main building blocks are the
// MetricsCollector, Metric and Counter classes.
//
// Example: counting function calls
//
// MetricsCollector collector;
//
// auto call_tracker = collector.MakeMetric(10);
//
// auto foo_calls = call_tracker->MakeCounter("foo_calls");
// auto bar_calls = call_tracker->MakeCounter("bar_calls");
//
// // Collect data every 1 second.
// collector.StartCollecting(std::chrono::seconds(1));
//
// void Foo() {
//   foo_calls.Increment();
//   DoSomeFooWork
//   ...
// }
//
// void Bar() {
//   bar_calls.Increment();
//   DoSomeBarWork
//   ...
// }

#ifndef COBALT_CLIENT_METRICS_H_
#define COBALT_CLIENT_METRICS_H_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "client/observation.h"

namespace cobalt {
namespace client {

// An SendObservationsFn is a callable object that takes a pointer to a vector
// of observations and returns a list of the observation indices for
// observations that failed to be sent.
typedef std::function<std::vector<size_t>(std::vector<Observation>*)>
    SendObservationsFn;

// A Counter allows you to keep track of the number of times an event has
// occured. Every counter has an associated metric part.
// A Counter can be incremented from an arbitrary number of threads.
class Counter {
 public:
  // Increments the counter by 1.
  inline void Increment() { counter_++; }

 private:
  friend class Metric;

  // Make a counter with the specified part name.
  static std::shared_ptr<Counter> Make(const std::string& part_name,
                                       uint32_t encoding_id) {
    return std::shared_ptr<Counter>(new Counter(part_name, encoding_id));
  }

  explicit Counter(const std::string& part_name, uint32_t encoding_id)
      : counter_(0), part_name_(part_name), encoding_id_(encoding_id) {}

  // Returns an integer ObservationPart and sets the counter's value to 0.
  // If the ObservationPart undo function is called, the counter's value is
  // added back on top of the counter.
  ObservationPart GetObservationPart();

  std::atomic<int64_t> counter_;
  std::string part_name_;
  uint32_t encoding_id_;
};

// A CollectionTimer tracks the amount of time elapsed between collection events
// for a particular metric in nanoseconds. (actual accuracy might be lower.)
class CollectionTimer {
 private:
  friend class Metric;

  // Returns an integer ObservationPart and resets the observation period to
  // now. If the ObservationPart undo function is called, the observation period
  // is reset to its start time.
  ObservationPart GetObservationPart();

  CollectionTimer(const std::string& part_name, uint32_t encoding_id)
      : part_name_(part_name), encoding_id_(encoding_id) {}

  std::string part_name_;
  uint32_t encoding_id_;
  // Timepoint at which the current collection period started.
  std::chrono::steady_clock::time_point collection_period_start_;
};

// A Metric allows you to group together several metric parts.
class Metric {
 public:
  // Makes a Counter associated with this metric.
  // The part_name specified must correspond to an integer part name.
  // The encoding_id specified must be the id of an encoding in the cobalt
  // config.
  std::shared_ptr<Counter> MakeCounter(const std::string& part_name,
                                       uint32_t encoding_id);

 private:
  friend class MetricsCollector;

  static std::shared_ptr<Metric> Make(uint32_t id);

  // When this factory method is used, observations for this metric will include
  // an observation part named |collection_period_part_name| and to be encoded
  // with |collection_period_encoding_id| which will contain the number of
  // nanoseconds covered by the observation. (Amount of time between two
  // collections)
  static std::shared_ptr<Metric> MakeWithCollectionTimer(
      uint32_t id, const std::string& collection_period_part_name,
      uint32_t collection_period_encoding_id);

  Metric(uint32_t id, std::unique_ptr<CollectionTimer> collection_timer)
      : id_(id), collection_period_timer_(std::move(collection_timer)) {}

  // Gets the Observation.
  Observation GetObservation();

  // Metric id.
  uint32_t id_;
  // List of counters.
  std::vector<std::shared_ptr<Counter>> counters_;
  std::unique_ptr<CollectionTimer> collection_period_timer_;
};

// A MetricsCollector tracks various metrics, collects their values into
// observations and sends them.
class MetricsCollector {
 public:
  // send_observations will be used to send the collected observations.
  explicit MetricsCollector(SendObservationsFn send_observations)
      : send_observations_(send_observations) {}

  // Equivalent to calling MakeMetric(id)->MakeCounter(part_name, encoding_id);
  std::shared_ptr<Counter> MakeCounter(uint32_t metric_id,
                                       const std::string& part_name,
                                       uint32_t encoding_id);

  // Makes a Metric associated with this MetricsCollector. This metric will be
  // collected when collection occurs.
  std::shared_ptr<Metric> MakeMetric(uint32_t id);

  std::shared_ptr<Metric> MakeMetricWithCollectionTimer(
      uint32_t id, const std::string& collection_period_part_name,
      uint32_t collection_period_encoding_id);

  // Starts a new thread that collects and attempts to send metrics every
  // |collection_interval|.
  // Calling StartCollecting more than once without first calling StopCollecting
  // has undefined behavior.
  void StartCollecting(std::chrono::nanoseconds collection_interval);

  // Instructs the collection thread started by StartCollecting to stop and
  // joins that thread.
  void StopCollecting();

  // CollectAll attempts to collect observations for all Metrics created with
  // this collector and send them using |send_observations|.
  void CollectAll();

 private:
  void CollectLoop(std::chrono::nanoseconds collection_interval);

  // List of Metric objects.
  std::vector<std::shared_ptr<Metric>> metrics_;
  // Thread on which the collection loop is run.
  std::thread collection_loop_;
  // Set to false to stop collection.
  bool collection_loop_continue_;
  // Call this function to send observations.
  SendObservationsFn send_observations_;
};

}  // namespace client
}  // namespace cobalt

#endif  // COBALT_CLIENT_METRICS_H_
