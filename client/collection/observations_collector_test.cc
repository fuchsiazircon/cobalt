// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "client/collection/observations_collector.h"

#include "gflags/gflags.h"
#include "glog/logging.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

const int64_t kPeriodSize = 1000;
const int64_t kPeriodCount = 1000;
const int64_t kThreadNum = 100;

namespace cobalt {
namespace client {

namespace {
// Function that increments a counter kPeriodSize * kPeriodCount times in
// kPeriodCount increments with some random jitter in between.
void DoIncrement(std::shared_ptr<Counter> counter) {
  for (int64_t i = 0; i < kPeriodCount; i++) {
    for (int64_t j = 0; j < kPeriodSize; j++) {
      counter->Increment();
    }
    // Introduce jitter to test.
    std::this_thread::sleep_for(std::chrono::microseconds(std::rand() % 100));
  }
}

// Sink is used to gather all the observations sent by the MetricFactory.
struct Sink {
  explicit Sink(bool with_errors) : with_errors(with_errors) {}

  std::vector<size_t> SendObservations(std::vector<Observation>* obs) {
    std::vector<size_t> errors;

    for (auto iter = std::make_move_iterator(obs->begin());
         std::make_move_iterator(obs->end()) != iter; iter++) {
      // Randomly fail to "send" some observations.
      if (with_errors && std::rand() % 5 == 0) {
        errors.push_back(
            std::distance(std::make_move_iterator(obs->begin()), iter));
        continue;
      }
      observations.push_back(*iter);
    }
    return errors;
  }

  std::vector<Observation> observations;
  bool with_errors;
};

}  // namespace

// Checks that Counters work correctly with many threads updating them.
TEST(Counter, Normal) {
  // Metric id.
  const int64_t id = 10;
  Sink sink(true);
  ObservationsCollector collector(
      std::bind(&Sink::SendObservations, &sink, std::placeholders::_1), 1);
  auto counter = collector.MakeCounter(id, "part_name");

  // Each thread will add kPeriodSize * kPeriodCount to the counter.
  int64_t expected = kPeriodSize * kPeriodCount * kThreadNum;
  std::vector<std::thread> threads;

  // Start all the incrementer threads.
  for (int i = 0; i < kThreadNum; i++) {
    threads.push_back(std::thread(DoIncrement, counter));
  }

  // Start the collection thread.
  collector.Start(std::chrono::microseconds(10));

  // Wait until all the incrementer threads have finished.
  for (auto iter = threads.begin(); iter != threads.end(); iter++) {
    iter->join();
  }
  // Wait just a bit more than one collection period after the last incrementer
  // thread is done in order to ensure all the data is collected before we stop
  // collection.
  std::this_thread::sleep_for(std::chrono::microseconds(11));

  // Stop the collection thread.
  collector.Stop();

  // Add up all the observations in the sink.
  int64_t actual = 0;
  for (auto iter = sink.observations.begin(); sink.observations.end() != iter;
       iter++) {
    actual += (*iter).parts[0].value.GetIntValue();
  }

  EXPECT_EQ(expected, actual);
}

TEST(Sampler, IntegerNoErrors) {
  // Metric id.
  const int64_t id = 10;
  Sink sink(false);
  ObservationsCollector collector(
      std::bind(&Sink::SendObservations, &sink, std::placeholders::_1), 1);

  auto int_sampler = collector.MakeIntegerSampler(id, "part_name", 10);

  int64_t primes[] = {2,  3,  5,  7,  11, 13, 17, 19, 23, 29, 31, 37,
                      41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83};
  int64_t expected = 1;
  for (size_t i = 0; i < 10; i++) {
    expected *= primes[i];
  }

  for (size_t i = 0; i < 15; i++) {
    int_sampler->LogObservation(primes[i]);
  }

  collector.CollectAll();

  int64_t actual = 1;
  for (auto iter = sink.observations.begin(); sink.observations.end() != iter;
       iter++) {
    actual *= (*iter).parts[0].value.GetIntValue();
  }

  EXPECT_EQ(expected, actual);
}

void DoLogObservation(std::shared_ptr<IntegerSampler> int_sampler) {
  std::random_device rd;
  std::default_random_engine gen(rd());
  // Uniformly sample from the set [0...20].
  std::uniform_int_distribution<> dis(0, 20);

  for (int64_t i = 0; i < kPeriodCount; i++) {
    for (int64_t j = 0; j < kPeriodSize; j++) {
      int_sampler->LogObservation(dis(gen));
    }
    // Introduce jitter to test.
    std::this_thread::sleep_for(std::chrono::microseconds(std::rand() % 100));
  }
}

TEST(Sampler, IntegerAverage) {
  // Metric id.
  const int64_t id = 10;
  Sink sink(false);
  ObservationsCollector collector(
      std::bind(&Sink::SendObservations, &sink, std::placeholders::_1), 1);

  // The IntegerSampler will collect at most 100 elements at a time.
  size_t sample_size = 100;
  auto int_sampler = collector.MakeIntegerSampler(id, "part_name", sample_size);

  // Each thread will log kPeriodSize * kPeriodCount times to the
  // IntegerSampler.
  std::vector<std::thread> threads;
  for (int i = 0; i < kThreadNum; i++) {
    threads.push_back(std::thread(DoLogObservation, int_sampler));
  }

  // Start the collection thread.
  collector.Start(std::chrono::microseconds(10));

  // Wait until all the logging threads have finished.
  for (auto iter = threads.begin(); iter != threads.end(); iter++) {
    iter->join();
  }

  // Wait just a bit more than one collection period after the last incrementer
  // thread is done in order to ensure all the data is collected before we stop
  // collection.
  std::this_thread::sleep_for(std::chrono::microseconds(11));

  // Stop the collection thread.
  collector.Stop();

  // In the worst case scenario, the number of collected observations is
  // kPeriodSize * kPeriodCount * kThreadNum.
  // In the worst case scenario, where every generated number is 20, the total
  // is 2*10^9. This comfortably fits in a 64 bits signed integer.
  int64_t total = 0;
  int64_t num_obs = 0;
  for (auto iter = sink.observations.begin(); sink.observations.end() != iter;
       iter++) {
    num_obs++;
    total += (*iter).parts[0].value.GetIntValue();
  }
  double actual = double(total) / double(num_obs);

  // We sample num_obs elements from the uniform distribution [0...20].
  // The central limit theorem tells us the average of these num_obs samples
  // will be normally distributed with the same mean as the uniform distribution
  // and a variance equal to 1/num_obs times the uniform distribution's
  // variance.
  double expected_mean = 20.0 / 2;
  double expected_stddev = std::sqrt((21.0 * 21.0) / 12.0 / num_obs);
  // We test to see if the observed mean is within 4.5 standard deviations of
  // the expected mean. This should allow the test to pass over 99.999% of the
  // time.
  EXPECT_NEAR(expected_mean, actual, expected_stddev * 4.5);
}

TEST(Sampler, CheckUniformity) {
  // Metric id.
  const int64_t id = 10;
  Sink sink(false);
  ObservationsCollector collector(
      std::bind(&Sink::SendObservations, &sink, std::placeholders::_1), 1);

  // The IntegerSampler will collect at most 100 elements at a time.
  size_t sample_size = 100;
  auto int_sampler = collector.MakeIntegerSampler(id, "part_name", sample_size);

  for (int64_t val = 0; val <= 20; val++) {
    for (size_t i = 0; i < 1000; i++) {
      int_sampler->LogObservation(val);
    }
  }

  collector.CollectAll();

  int64_t total = 0;
  int64_t num_obs = 0;
  for (auto iter = sink.observations.begin(); sink.observations.end() != iter;
       iter++) {
    num_obs++;
    total += (*iter).parts[0].value.GetIntValue();
  }
  double actual = double(total) / double(num_obs);

  // We sample num_obs elements from the uniform distribution [0...20].
  // The central limit theorem tells us the average of these num_obs samples
  // will be normally distributed with the same mean as the uniform distribution
  // and a variance equal to 1/num_obs times the uniform distribution's
  // variance.
  double expected_mean = 20.0 / 2;
  double expected_stddev = std::sqrt((21.0 * 21.0) / 12.0 / num_obs);
  // We test to see if the observed mean is within 4.5 standard deviations of
  // the expected mean. This should allow the test to pass over 99.999% of the
  // time.
  EXPECT_NEAR(expected_mean, actual, expected_stddev * 4.5);
}

// Check that the integer value part work correctly.
TEST(ValuePart, IntValuePart) {
  ValuePart value = ValuePart::MakeIntValuePart(10);
  EXPECT_EQ(10, value.GetIntValue());
  EXPECT_TRUE(value.IsIntValue());
  EXPECT_EQ(ValuePart::INT, value.Which());
}
}  // namespace client
}  // namespace cobalt
