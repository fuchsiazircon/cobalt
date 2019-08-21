// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/undated_event_manager.h"

#include <memory>
#include <string>

#include <google/protobuf/text_format.h>
#include <google/protobuf/util/message_differencer.h>

#include "gtest/gtest.h"
#include "src/algorithms/rappor/rappor_encoder.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/datetime_util.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/logger/encoder.h"
#include "src/logger/event_aggregator.h"
#include "src/logger/fake_logger.h"
#include "src/logger/logger_test_utils.h"
#include "src/logger/project_context.h"
#include "src/logger/status.h"
#include "src/logger/testing_constants.h"
#include "src/pb/observation.pb.h"
#include "src/pb/observation2.pb.h"
#include "src/registry/encodings.pb.h"
#include "src/registry/packed_event_codes.h"
#include "src/system_data/client_secret.h"

#ifndef PROTO_LITE
using ::google::protobuf::util::MessageDifferencer;
#endif

namespace cobalt {

using encoder::ClientSecret;
using encoder::SystemDataInterface;

using util::EncryptedMessageMaker;
using util::IncrementingSteadyClock;
using util::IncrementingSystemClock;

namespace logger {

using testing::FakeObservationStore;
using testing::GetTestProject;
using testing::MockConsistentProtoStore;
using testing::TestUpdateRecipient;

namespace {
std::tm kSystemTime = {
    .tm_sec = 30,
    .tm_min = 20,
    .tm_hour = 10,
    .tm_mday = 2,    // 2nd
    .tm_mon = 7,     // August
    .tm_year = 119,  // 2019
};
const auto kSystemTimePoint = std::chrono::system_clock::from_time_t(std::mktime(&kSystemTime));
constexpr int kDayIndex = 18110;  // 2019-08-02

// Filenames for constructors of ConsistentProtoStores
constexpr char kAggregateStoreFilename[] = "local_aggregate_store_backup";
constexpr char kObsHistoryFilename[] = "obs_history_backup";

}  // namespace

class UndatedEventManagerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    observation_store_ = std::make_unique<FakeObservationStore>();
    update_recipient_ = std::make_unique<TestUpdateRecipient>();
    observation_encrypter_ = EncryptedMessageMaker::MakeUnencrypted();
    observation_writer_ = std::make_unique<ObservationWriter>(
        observation_store_.get(), update_recipient_.get(), observation_encrypter_.get());
    encoder_ = std::make_unique<Encoder>(ClientSecret::GenerateNewSecret(), system_data_.get());
    local_aggregate_proto_store_ =
        std::make_unique<MockConsistentProtoStore>(kAggregateStoreFilename);
    obs_history_proto_store_ = std::make_unique<MockConsistentProtoStore>(kObsHistoryFilename);
    event_aggregator_ = std::make_unique<EventAggregator>(encoder_.get(), observation_writer_.get(),
                                                          local_aggregate_proto_store_.get(),
                                                          obs_history_proto_store_.get());
    internal_logger_ = std::make_unique<testing::FakeLogger>();

    mock_clock_ = std::make_unique<IncrementingSystemClock>(std::chrono::system_clock::duration(0));
    mock_clock_->set_time(kSystemTimePoint);
    mock_steady_clock_ = std::make_unique<IncrementingSteadyClock>();

    undated_event_manager_ = std::make_unique<UndatedEventManager>(
        encoder_.get(), event_aggregator_.get(), observation_writer_.get(), system_data_.get(),
        mock_steady_clock_.get());
    undated_event_manager_->SetInternalLogger(internal_logger_.get());
  }

  void TearDown() override {
    event_aggregator_.reset();
    undated_event_manager_.reset();
  }

  std::unique_ptr<UndatedEventManager> undated_event_manager_;
  std::unique_ptr<testing::FakeLogger> internal_logger_;
  std::unique_ptr<ObservationWriter> observation_writer_;
  std::unique_ptr<FakeObservationStore> observation_store_;
  std::unique_ptr<TestUpdateRecipient> update_recipient_;
  std::unique_ptr<IncrementingSystemClock> mock_clock_;
  std::unique_ptr<IncrementingSteadyClock> mock_steady_clock_;

 private:
  std::unique_ptr<Encoder> encoder_;
  std::unique_ptr<EventAggregator> event_aggregator_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<SystemDataInterface> system_data_;
  std::unique_ptr<MockConsistentProtoStore> local_aggregate_proto_store_;
  std::unique_ptr<MockConsistentProtoStore> obs_history_proto_store_;
};

TEST_F(UndatedEventManagerTest, OneImmediatelyFlushedEvent) {
  auto project_context = GetTestProject(testing::all_report_types::kCobaltRegistryBase64);
  ASSERT_EQ(kOK, undated_event_manager_->UpdateProjects(*project_context));

  // Create an event and save it.
  auto event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(42);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kErrorOccurredMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));

  // Check that no immediate Observations were generated.
  EXPECT_EQ(0, observation_store_->num_observations_added());
  EXPECT_EQ(1, undated_event_manager_->NumSavedEvents());

  // Flush the saved events, this will generate observations.
  ASSERT_EQ(kOK, undated_event_manager_->Flush(mock_clock_.get()));
  EXPECT_EQ(0, undated_event_manager_->NumSavedEvents());

  // Now there should be an observation.
  EXPECT_EQ(1, observation_store_->num_observations_added());
  // Monotonic clock was not advanced, so the day index is the current one.
  EXPECT_EQ(kDayIndex, observation_store_->metadata_received[0]->day_index());
}

TEST_F(UndatedEventManagerTest, OneDayDelayInSystemClockAccuracy) {
  auto project_context = GetTestProject(testing::all_report_types::kCobaltRegistryBase64);
  ASSERT_EQ(kOK, undated_event_manager_->UpdateProjects(*project_context));

  // Create an event and save it.
  auto event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(42);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kErrorOccurredMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));

  // Check that no immediate Observations were generated.
  EXPECT_EQ(0, observation_store_->num_observations_added());
  EXPECT_EQ(1, undated_event_manager_->NumSavedEvents());

  // One day later, the clock is finally accurate, flush the saved events, this will generate
  // observations.
  mock_steady_clock_->increment_by(std::chrono::hours(24));
  ASSERT_EQ(kOK, undated_event_manager_->Flush(mock_clock_.get()));
  EXPECT_EQ(0, undated_event_manager_->NumSavedEvents());

  // Now there should be an observation.
  EXPECT_EQ(1, observation_store_->num_observations_added());
  // Day index is from the previous day, due to the monotonic time advancing one day.
  EXPECT_EQ(kDayIndex - 1, observation_store_->metadata_received[0]->day_index());
}

TEST_F(UndatedEventManagerTest, TooManyEventsToStore) {
  auto project_context = GetTestProject(testing::all_report_types::kCobaltRegistryBase64);
  ASSERT_EQ(kOK, undated_event_manager_->UpdateProjects(*project_context));

  // Create some events and save them. These will be dropped
  auto event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(1);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kDeviceBootsMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));
  event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(99);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kErrorOccurredMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));
  event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(99);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kFeaturesActiveMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));
  event_record = std::make_unique<EventRecord>();
  event_record->event->mutable_occurrence_event()->set_event_code(98);
  event_record->metric =
      project_context->GetMetric(testing::all_report_types::kErrorOccurredMetricId);
  ASSERT_NE(nullptr, event_record->metric);
  ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));

  // Save events beyond the max size of the cache.
  // Each event is on a different day.
  for (int i = kMaxSavedEventRecords + 5; i > 0; i--) {
    mock_steady_clock_->increment_by(std::chrono::hours(24));
    event_record = std::make_unique<EventRecord>();
    event_record->event->mutable_occurrence_event()->set_event_code(i);
    event_record->metric =
        project_context->GetMetric(testing::all_report_types::kErrorOccurredMetricId);
    ASSERT_NE(nullptr, event_record->metric);
    ASSERT_EQ(kOK, undated_event_manager_->Save(std::move(event_record)));
  }

  // Check that no immediate Observations were generated.
  ASSERT_EQ(0, observation_store_->num_observations_added());
  EXPECT_EQ(kMaxSavedEventRecords, undated_event_manager_->NumSavedEvents());

  // Flush the saved events, this will generate observations.
  ASSERT_EQ(kOK, undated_event_manager_->Flush(mock_clock_.get()));
  EXPECT_EQ(0, undated_event_manager_->NumSavedEvents());

  // Now there should be the maximum cache size of observation.
  EXPECT_EQ(kMaxSavedEventRecords, observation_store_->num_observations_added());
  for (int i = 0; i < kMaxSavedEventRecords; i++) {
    EXPECT_EQ(testing::all_report_types::kErrorOccurredMetricId,
              observation_store_->metadata_received[i]->metric_id());
    // Day index starts from |kMaxSavedEventRecords|-1 days ago and ends at today.
    EXPECT_EQ(kDayIndex - (kMaxSavedEventRecords - 1) + i,
              observation_store_->metadata_received[i]->day_index());
  }
}

}  // namespace logger
}  // namespace cobalt
