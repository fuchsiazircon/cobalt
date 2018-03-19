#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <thread>
#include <vector>

const int64_t kPeriodSize = 1000;
const int64_t kPeriodCount = 1000;
const int64_t kThreadNum = 100;
const int64_t kMaxSleep = 10;


struct IntValue {
  int64_t value;
};

class Counter {
 public:
  static std::shared_ptr<Counter> Create() {
    return std::shared_ptr<Counter>(new Counter());
  }

  void Increment() { counter_++; }

  int64_t Value() const { return counter_; }

 private:
  friend class Metric;

  explicit Counter() {}

  std::unique_ptr<IntValue> GetValue() {
    std::unique_ptr<IntValue> value(new IntValue);
    value->value = counter_.exchange(0);
    return std::move(value);
  }

  std::atomic<int64_t> counter_;
};

struct ObservationPart {
  ObservationPart(std::string part_name, std::unique_ptr<IntValue> value)
      : part_name(part_name), value(std::move(value)) {}

  std::string part_name;
  std::unique_ptr<IntValue> value;
};

struct Observation {
  uint32_t metric_id;
  std::vector<ObservationPart> parts;
};

struct Sink {
  bool SendObservations(std::vector<std::unique_ptr<Observation>>* obs) {
    for (auto iter = std::make_move_iterator(obs->begin());
         std::make_move_iterator(obs->end()) != iter; iter++)
      observations.push_back(*iter);
  }

  std::vector<std::unique_ptr<Observation>> observations;
};

class Metric {
  public:
   static std::shared_ptr<Metric> Create(uint32_t id) {
     return std::shared_ptr<Metric>(new Metric(id));
   }

   std::shared_ptr<Counter> CreateCounter(std::string part_name) {
     auto counter = Counter::Create();
     counters_[part_name] = counter;
     return counter;
   }

  private:
   friend class MetricsFactory;

   explicit Metric(uint32_t id) : id_(id) {}

   std::unique_ptr<Observation> GetObservation() {
     std::unique_ptr<Observation> observation(new Observation);
     observation->metric_id = id_;

     for (auto iter = counters_.begin(); iter != counters_.end(); iter++) {
       observation->parts.push_back(
           ObservationPart(iter->first, iter->second->GetValue()));
     }
     return observation;
   }

   uint32_t id_;
   std::map<std::string, std::shared_ptr<Counter>> counters_;
};

class MetricsFactory {
 public:
  MetricsFactory() { sink_ = std::shared_ptr<Sink>(new Sink()); }

  std::shared_ptr<Counter> CreateCounter(int64_t metric_id) {
    return CreateMetric(metric_id)->CreateCounter("");
  }

  std::shared_ptr<Metric> CreateMetric(uint32_t id) {
    auto metric = Metric::Create(id);
    metrics_[id] = metric;
    return metric;
  }

  void StartSending() {
    send_loop_continue_ = true;
    send_loop_ = std::thread(&MetricsFactory::SendLoop, this);
  }

  void StopSending() {
    send_loop_continue_ = false;
    send_loop_.join();
  }

  void SendAll() {
    std::vector<std::unique_ptr<Observation>> observations;
    for (auto iter = metrics_.begin(); iter != metrics_.end(); iter++) {
      observations.push_back(std::move(iter->second->GetObservation()));
    }
    sink_->SendObservations(&observations);
  }

  std::shared_ptr<Sink> GetSink() { return sink_; }

 private:
  void SendLoop() {
    while (send_loop_continue_) {
      SendAll();
      std::this_thread::sleep_for(std::chrono::microseconds(10));
    }
  }

  std::map<uint32_t, std::shared_ptr<Metric>> metrics_;
  std::thread send_loop_;
  bool send_loop_continue_;
  std::shared_ptr<Sink> sink_;
};

// Testing code is below

void Incrementer(std::shared_ptr<Counter> counter) {
  for (int64_t i = 0; i < kPeriodCount; i++) {
    for (int64_t j = 0; j < kPeriodSize; j++) {
      counter->Increment();
    }
    // Introduce jitter to test.
    std::this_thread::sleep_for(std::chrono::microseconds(std::rand() % 100));
  }
}

void TestCounter() {
  int64_t id = 10;
  MetricsFactory factory;
  auto counter = factory.CreateCounter(id);

  std::vector<std::thread> threads;
  for (int i = 0; i < kThreadNum; i++) {
    threads.push_back(std::thread(Incrementer, counter));
  }
  factory.StartSending();
  for (auto iter = threads.begin(); iter != threads.end(); iter++) {
    iter->join();
  }

  int64_t expected = kPeriodSize * kPeriodCount * kThreadNum;
  factory.StopSending();

  int64_t actual = 0;
  auto sink = factory.GetSink();
  for (auto iter = sink->observations.begin(); sink->observations.end() != iter;
       iter++) {
    actual += (*iter)->parts[0].value->value;
  }

  std::cout << "Counter Value: " << actual << std::endl;
  if (expected == actual) {
    std::cout << "Got expected value!" << std::endl;
  } else {
    std::cout << "Got unexpected value!" << std::endl;
  }
}

int main(int argc, char** argv) {
  TestCounter();
}
