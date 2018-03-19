#pragma once
// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <thread>
#include <vector>

namespace cobalt {
namespace client {

typedef std::function<void()> UndoFunction;

struct IntValue {
  IntValue(int64_t value, UndoFunction undo) : value(value), undo(undo) {}

  int64_t value;
  UndoFunction undo;
};

class Counter {
 public:
  static std::shared_ptr<Counter> Create() {
    return std::shared_ptr<Counter>(new Counter());
  }

  void Increment() { counter_++; }

 private:
  friend class Metric;

  explicit Counter() : counter_(0) {}
  IntValue GetValue();

  std::atomic<int64_t> counter_;
};

struct ObservationPart {
  ObservationPart(std::string part_name, IntValue value)
      : part_name(part_name), value(std::move(value)) {}

  std::string part_name;
  // Generalize beyond integers.
  IntValue value;
};

struct Observation {
  uint32_t metric_id;
  std::vector<ObservationPart> parts;
};

typedef std::function<std::vector<size_t>(std::vector<Observation>*)>
    ObservationsSender;

class Metric {
 public:
  static std::shared_ptr<Metric> Create(uint32_t id);

  std::shared_ptr<Counter> CreateCounter(std::string part_name);

 private:
  friend class MetricsFactory;

  explicit Metric(uint32_t id) : id_(id) {}

  Observation GetObservation();

  uint32_t id_;
  std::map<std::string, std::shared_ptr<Counter>> counters_;
};

class MetricsFactory {
 public:
  MetricsFactory(ObservationsSender send_observations)
      : send_observations_(send_observations) {}

  std::shared_ptr<Counter> CreateCounter(int64_t metric_id);

  std::shared_ptr<Metric> CreateMetric(uint32_t id);

  void StartCollecting();

  void StopCollecting();

  void CollectAll();

 private:
  void CollectLoop();

  std::map<uint32_t, std::shared_ptr<Metric>> metrics_;
  std::thread send_loop_;
  bool send_loop_continue_;
  ObservationsSender send_observations_;
};

}  // namespace client
}  // namespace cobalt
