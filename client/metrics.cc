// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/metrics.h"

namespace cobalt {
namespace client {

ObservationPart Counter::GetObservationPart() {
  int64_t value = counter_.exchange(0);
  return ObservationPart(part_name_, value,
                         [this, value]() { counter_ += value; });
}

std::shared_ptr<Metric> Metric::Create(uint32_t id) {
  return std::shared_ptr<Metric>(new Metric(id));
}

std::shared_ptr<Counter> Metric::CreateCounter(const std::string& part_name) {
  auto counter = Counter::Create(part_name);
  counters_[part_name] = counter;
  return counter;
}

Observation Metric::GetObservation() {
  Observation observation;
  observation.metric_id = id_;

  for (auto iter = counters_.begin(); iter != counters_.end(); iter++) {
    observation.parts.push_back(iter->second->GetObservationPart());
  }
  return observation;
}

std::shared_ptr<Counter> MetricsFactory::CreateCounter(int64_t metric_id) {
  return CreateMetric(metric_id)->CreateCounter("");
}

std::shared_ptr<Metric> MetricsFactory::CreateMetric(uint32_t id) {
  auto metric = Metric::Create(id);
  metrics_[id] = metric;
  return metric;
}

void MetricsFactory::StartCollecting() {
  collection_loop_continue_ = true;
  collection_loop_ = std::thread(&MetricsFactory::CollectLoop, this);
}

void MetricsFactory::StopCollecting() {
  collection_loop_continue_ = false;
  collection_loop_.join();
}

void MetricsFactory::CollectAll() {
  std::vector<Observation> observations;
  for (auto iter = metrics_.begin(); iter != metrics_.end(); iter++) {
    observations.push_back(iter->second->GetObservation());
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

void MetricsFactory::CollectLoop() {
  while (collection_loop_continue_) {
    CollectAll();
    // TODO(azani): Make this configurable.
    std::this_thread::sleep_for(std::chrono::microseconds(100));
  }
}
}  // namespace client
}  // namespace cobalt
