// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LOCAL_AGGREGATION_TEST_UTILS_TEST_EVENT_AGGREGATOR_MGR_H_
#define COBALT_SRC_LOCAL_AGGREGATION_TEST_UTILS_TEST_EVENT_AGGREGATOR_MGR_H_

#include "src/local_aggregation/event_aggregator_mgr.h"
#include "src/logger/logger_test_utils.h"

namespace cobalt::local_aggregation {

using encoder::ClientSecret;
using encoder::SystemDataInterface;
using logger::Encoder;
using logger::EventRecord;
using logger::kInvalidArguments;
using logger::kOK;
using logger::MetricReportId;
using logger::ObservationWriter;
using logger::ProjectContext;
using logger::Status;
using logger::testing::ExpectedUniqueActivesObservations;
using logger::testing::FakeObservationStore;
using logger::testing::GetTestProject;
using logger::testing::MakeAggregationConfig;
using logger::testing::MakeAggregationKey;
using logger::testing::MockConsistentProtoStore;
using logger::testing::TestUpdateRecipient;
using util::EncryptedMessageMaker;
using util::IncrementingSteadyClock;
using util::IncrementingSystemClock;
using util::TimeToDayIndex;

// Filenames for constructors of ConsistentProtoStores
constexpr char kAggregateStoreFilename[] = "local_aggregate_store_backup";
constexpr char kObsHistoryFilename[] = "obs_history_backup";

// Number of seconds in a day
constexpr int kDay = 60 * 60 * 24;
// Number of seconds in an ideal year
constexpr int kYear = kDay * 365;

class LocalAggregationTestingMocks {
 public:
  LocalAggregationTestingMocks() {
    observation_store_ = std::make_unique<FakeObservationStore>();
    update_recipient_ = std::make_unique<TestUpdateRecipient>();
    observation_encrypter_ = EncryptedMessageMaker::MakeUnencrypted();
    observation_writer_ = std::make_unique<ObservationWriter>(
        observation_store_.get(), update_recipient_.get(), observation_encrypter_.get());
    encoder_ = std::make_unique<Encoder>(system_data::ClientSecret::GenerateNewSecret(),
                                         system_data_.get());
    local_aggregate_proto_store_ =
        std::make_unique<MockConsistentProtoStore>(kAggregateStoreFilename);
    obs_history_proto_store_ = std::make_unique<MockConsistentProtoStore>(kObsHistoryFilename);
  }

  // Clears the FakeObservationStore and resets counts of Observations received
  // by the FakeObservationStore and the TestUpdateRecipient.
  void ResetObservationStore() {
    observation_store_->messages_received.clear();
    observation_store_->metadata_received.clear();
    observation_store_->ResetObservationCounter();
    update_recipient_->invocation_count = 0;
  }

  std::unique_ptr<MockConsistentProtoStore> local_aggregate_proto_store_;
  std::unique_ptr<MockConsistentProtoStore> obs_history_proto_store_;
  std::unique_ptr<ObservationWriter> observation_writer_;
  std::unique_ptr<Encoder> encoder_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<TestUpdateRecipient> update_recipient_;
  std::unique_ptr<FakeObservationStore> observation_store_;
  std::unique_ptr<system_data::SystemDataInterface> system_data_;

  IncrementingSystemClock* unowned_test_clock_;  // Used by the worker threads.
  IncrementingSteadyClock* test_steady_clock_;   // Used to trigger scheduled calls.
};

// Class to be used in testing to access the internal state of the tested objects.
class TestEventAggregatorManager : public EventAggregatorManager {
 public:
  static std::unique_ptr<TestEventAggregatorManager> GetTestEventAggregatorManager() {
    auto mocks_ = std::make_unique<LocalAggregationTestingMocks>();

    auto test_event_aggregator_manager = std::make_unique<TestEventAggregatorManager>(
        mocks_->encoder_.get(), mocks_->observation_writer_.get(),
        mocks_->local_aggregate_proto_store_.get(), mocks_->obs_history_proto_store_.get());

    auto incrementing_steady_clock =
        std::make_unique<IncrementingSteadyClock>(std::chrono::system_clock::duration(0));
    mocks_->test_steady_clock_ = incrementing_steady_clock.get();
    test_event_aggregator_manager->SetSteadyClock(std::move(incrementing_steady_clock));

    test_event_aggregator_manager->local_aggregation_testing_mocks_ = std::move(mocks_);
    return test_event_aggregator_manager;
  }

  void Start(std::unique_ptr<util::SystemClockInterface> clock) {
    local_aggregation_testing_mocks_->unowned_test_clock_ = (IncrementingSystemClock* )clock.get();
    EventAggregatorManager::Start(std::move(clock));
  }

  // Triggers an out of schedule run of GenerateObservations(). This does not change the schedule
  // of future runs.
  logger::Status GenerateObservations(uint32_t day_index_utc, uint32_t day_index_local = 0u) {
    return EventAggregatorManager::aggregate_store_->GenerateObservations(day_index_utc,
                                                                          day_index_local);
  }

  // Triggers an out of schedule run of GarbageCollect(). This does not change the schedule of
  // future runs.
  logger::Status GarbageCollect(uint32_t day_index_utc, uint32_t day_index_local = 0u) {
    return EventAggregatorManager::aggregate_store_->GarbageCollect(day_index_utc, day_index_local);
  }

  // Returns the number of aggregates of type per_device_numeric_aggregates.
  uint32_t NumPerDeviceNumericAggregatesInStore() {
    int count = 0;
    for (const auto& aggregates :
         EventAggregatorManager::aggregate_store_->protected_aggregate_store_.lock()
             ->local_aggregate_store.by_report_key()) {
      if (aggregates.second.has_numeric_aggregates()) {
        count += aggregates.second.numeric_aggregates().by_component().size();
      }
    }
    return count;
  }

  // Advances |test_clock_| by |num_seconds| seconds.
  void AdvanceClock(int num_seconds) {
    local_aggregation_testing_mocks_->unowned_test_clock_->increment_by(
        std::chrono::seconds(num_seconds));
    local_aggregation_testing_mocks_->test_steady_clock_->increment_by(
        std::chrono::seconds(num_seconds));
  }

 protected:
  std::unique_ptr<LocalAggregationTestingMocks> local_aggregation_testing_mocks_;

  TestEventAggregatorManager(const logger::Encoder* encoder,
                             const logger::ObservationWriter* observation_writer,
                             util::ConsistentProtoStore* local_aggregate_proto_store,
                             util::ConsistentProtoStore* obs_history_proto_store)
      : EventAggregatorManager(encoder, observation_writer, local_aggregate_proto_store,
                               obs_history_proto_store){};

  // Sets the EventAggregatorManager's SteadyClockInterface.
  void SetSteadyClock(std::unique_ptr<util::SteadyClockInterface> clock) {
    EventAggregatorManager::steady_clock_ = std::move(clock);
  }
};

}  // namespace cobalt::local_aggregation

#endif  // COBALT_SRC_LOCAL_AGGREGATION_TEST_UTILS_TEST_EVENT_AGGREGATOR_MGR_H_
