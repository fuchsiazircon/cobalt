// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/metrics.h"

namespace cobalt {
namespace client {

ObservationPart Counter::GetObservationPart() {
  // Atomically swaps the value in counter_ for 0 and puts the former value of
  // counter_ in value.
  ValuePart value = ValuePart::MakeIntValuePart(counter_.exchange(0));
  // If the undo function is called, it adds |value| back to the counter_.
  return ObservationPart(part_name_, encoding_id_, value,
                         [this, value]() { counter_ += value.GetIntValue(); });
}

ObservationPart CollectionTimer::GetObservationPart() {
  auto now = std::chrono::steady_clock::now();
  auto start = collection_period_start_;
  auto period =
      std::chrono::duration_cast<std::chrono::nanoseconds>(now - start);
  collection_period_start_ = now;
  ValuePart value = ValuePart::MakeIntValuePart(period.count());
  return ObservationPart(part_name_, encoding_id_, value,
                         [this, start]() { collection_period_start_ = start; });
}

std::shared_ptr<Metric> Metric::Make(uint32_t id) {
  // An empty string for the collection period part name disables the collection
  // timer.
  return std::shared_ptr<Metric>(new Metric(id, nullptr));
}

std::shared_ptr<Metric> Metric::MakeWithCollectionTimer(
    uint32_t id, const std::string& collection_period_part_name,
    uint32_t collection_period_encoding_id) {
  return std::shared_ptr<Metric>(new Metric(
      id, std::unique_ptr<CollectionTimer>(new CollectionTimer(
              collection_period_part_name, collection_period_encoding_id))));
}

std::shared_ptr<Counter> Metric::MakeCounter(const std::string& part_name,
                                             uint32_t encoding_id) {
  auto counter = Counter::Make(part_name, encoding_id);
  counters_.push_back(counter);
  return counter;
}

Observation Metric::GetObservation() {
  Observation observation;
  observation.metric_id = id_;

  for (auto iter = counters_.begin(); iter != counters_.end(); iter++) {
    observation.parts.push_back((*iter)->GetObservationPart());
  }

  if (collection_period_timer_) {
    observation.parts.push_back(collection_period_timer_->GetObservationPart());
  }

  return observation;
}

std::shared_ptr<Counter> MetricsCollector::MakeCounter(
    uint32_t metric_id, const std::string& part_name, uint32_t encoding_id) {
  return MakeMetric(metric_id)->MakeCounter(part_name, encoding_id);
}

std::shared_ptr<Metric> MetricsCollector::MakeMetric(uint32_t id) {
  auto metric = Metric::Make(id);
  metrics_.push_back(metric);
  return metric;
}

void MetricsCollector::StartCollecting(
    std::chrono::nanoseconds collection_interval) {
  collection_loop_continue_ = true;
  collection_loop_ =
      std::thread(&MetricsCollector::CollectLoop, this, collection_interval);
}

void MetricsCollector::StopCollecting() {
  collection_loop_continue_ = false;
  collection_loop_.join();
}

void MetricsCollector::CollectAll() {
  std::vector<Observation> observations;
  for (auto iter = metrics_.begin(); iter != metrics_.end(); iter++) {
    observations.push_back((*iter)->GetObservation());
  }
  auto errors = send_observations_(&observations);

  // Undo failed observations.
  for (auto iter = errors.begin(); iter != errors.end(); iter++) {
    for (auto parts_iter = observations[*iter].parts.begin();
         parts_iter != observations[*iter].parts.end(); parts_iter++) {
      parts_iter->undo();
    }
  }
}

void MetricsCollector::CollectLoop(
    std::chrono::nanoseconds collection_interval) {
  while (collection_loop_continue_) {
    CollectAll();
    // TODO(azani): Add jitter.
    std::this_thread::sleep_for(collection_interval);
  }
}
}  // namespace client
}  // namespace cobalt
