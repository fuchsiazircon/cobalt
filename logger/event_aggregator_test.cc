// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/event_aggregator.h"

#include <google/protobuf/text_format.h>
#include <google/protobuf/util/message_differencer.h>

#include "./event.pb.h"
#include "./gtest.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStoreUpdateRecipient;
using encoder::ObservationStoreWriterInterface;
using encoder::SystemDataInterface;
using google::protobuf::util::MessageDifferencer;
using util::EncryptedMessageMaker;

namespace logger {

namespace {

static const uint32_t kCustomerId = 1;
static const uint32_t kProjectId = 1;
static const char kCustomerName[] = "Fuchsia";
static const char kProjectName[] = "Cobalt";
static const uint32_t kCurrentDayIndex = 100;

// Pairs (metric ID, report ID) for the locally aggregated reports defined in
// |kGAMetricDefinitions| and |kDogfoodMetricDefinitions|.
const std::pair<uint32_t, uint32_t> kDeviceBootsMetricReportId =
    std::make_pair(9, 91);
const std::pair<uint32_t, uint32_t> kFeaturesActiveMetricReportId =
    std::make_pair(11, 201);
const std::pair<uint32_t, uint32_t> kErrorsOccurredMetricReportId =
    std::make_pair(12, 501);
const std::pair<uint32_t, uint32_t> kEventsOccurredMetricReportId =
    std::make_pair(10, 401);

// Metric definitions for a fake GA-release project.
static const char kGAMetricDefinitions[] = R"(
metric {
  metric_name: "DeviceBoots"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 9
  max_event_type_index: 2
  reports: {
    report_name: "DeviceBoots_UniqueDevices"
    id: 91
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: SMALL
    window_size: 1
  }
}

metric {
  metric_name: "SomeFeaturesActive"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 11
  max_event_type_index: 5
  reports: {
    report_name: "SomeFeaturesActive_UniqueDevices"
    id: 201
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: LARGE
    window_size: 7
    window_size: 30
  }
}

metric {
  metric_name: "SomeErrorsOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 12
  max_event_type_index: 3
  reports: {
    report_name: "SomeErrorsOccurred_UniqueDevices"
    id: 501
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: LARGE
    window_size: 1
    window_size: 7
  }
}

)";

// Metric Definitions for a fake dogfood-release project.
static const char kDogfoodMetricDefinitions[] = R"(
metric {
  metric_name: "DeviceBoots"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 9
  max_event_type_index: 2
  reports: {
    report_name: "DeviceBoots_UniqueDevices"
    id: 91
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: SMALL
    window_size: 1
  }
}

metric {
  metric_name: "SomeEventsOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 10
  max_event_type_index: 5
  reports: {
    report_name: "SomeEventsOccurred_SimpleCount"
    id: 301
    report_type: SIMPLE_OCCURRENCE_COUNT
    local_privacy_noise_level: SMALL
  }
  reports: {
    report_name: "SomeEventsOccurred_UniqueDevices"
    id: 401
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: NONE
    window_size: 1
    window_size: 7
  }
}

metric {
  metric_name: "SomeFeaturesActive"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 11
  max_event_type_index: 5
  reports: {
    report_name: "SomeFeaturesActive_UniqueDevices"
    id: 201
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: SMALL
    window_size: 1
    window_size: 7
    window_size: 30
  }
}

)";

// Creates and populates an OccurrenceEvent proto message.
Event MakeOccurrenceEvent(const Project& project, uint32_t metric_id,
                          uint32_t day_index, uint32_t event_type_index) {
  Event event;
  event.mutable_occurrence_event()->set_event_type_index(event_type_index);
  event.set_customer_id(project.customer_id());
  event.set_project_id(project.project_id());
  event.set_metric_id(metric_id);
  event.set_day_index(day_index);
  return event;
}

// Populates a MetricDefinitions proto message with data parsed from serialized
// metric definitions in the form of a string.
bool PopulateMetricDefinitions(const char metric_string[],
                               MetricDefinitions* metric_definitions) {
  google::protobuf::TextFormat::Parser parser;
  return parser.ParseFromString(metric_string, metric_definitions);
}

// A mock observation store. Used to construct an EventAggregator for testing.
class FakeObservationStore : public ObservationStoreWriterInterface {
 public:
  StoreStatus AddEncryptedObservation(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) override {
    messages_received.emplace_back(std::move(message));
    metadata_received.emplace_back(std::move(metadata));
    return kOk;
  }

  std::vector<std::unique_ptr<EncryptedMessage>> messages_received;
  std::vector<std::unique_ptr<ObservationMetadata>> metadata_received;
};

// A mock update recipient. Used to construct an EventAggregator for testing.
class TestUpdateRecipient : public ObservationStoreUpdateRecipient {
 public:
  void NotifyObservationsAdded() override { invocation_count++; }

  int invocation_count = 0;
};

}  // namespace

class EventAggregatorTest : public ::testing::Test {
 protected:
  // Constructs an EventAggregator with a mock ObservationWriter. Constructs
  // ProjectContexts for two different projects, a "GA" project and a "dogfood"
  // project, and creates LocalAggregationKeys for each locally aggregated
  // report in the two projects. Does not provide either project's config to the
  // EventAggregator.
  void SetUp() {
    // Build the GA project's MetricDefinitions, ProjectContext, and aggregation
    // info.
    auto ga_metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(PopulateMetricDefinitions(kGAMetricDefinitions,
                                          ga_metric_definitions.get()));
    ga_project_context_.reset(
        new ProjectContext(kCustomerId, kProjectId, kCustomerName, kProjectName,
                           std::move(ga_metric_definitions)));
    ga_project_context_->PopulateAggregationMaps(&ga_aggregation_keys_,
                                                 &ga_aggregation_configs_);

    // Build the dogfood project's MetricDefinitions, ProjectContext, and
    // aggregation info.
    auto dogfood_metric_definitions = std::make_unique<MetricDefinitions>();
    ASSERT_TRUE(PopulateMetricDefinitions(kDogfoodMetricDefinitions,
                                          dogfood_metric_definitions.get()));
    dogfood_project_context_.reset(new ProjectContext(
        kCustomerId, kProjectId, kCustomerName, kProjectName,
        std::move(dogfood_metric_definitions), ReleaseStage::DOGFOOD));
    dogfood_project_context_->PopulateAggregationMaps(
        &dogfood_aggregation_keys_, &dogfood_aggregation_configs_);

    // Construct an EventAggregator.
    observation_store_.reset(new FakeObservationStore);
    update_recipient_.reset(new TestUpdateRecipient);
    observation_encrypter_.reset(
        new EncryptedMessageMaker("", EncryptedMessage::NONE));
    observation_writer_.reset(
        new ObservationWriter(observation_store_.get(), update_recipient_.get(),
                              observation_encrypter_.get()));
    encoder_.reset(
        new Encoder(ClientSecret::GenerateNewSecret(), system_data_.get()));
    local_aggregate_store_.reset(new LocalAggregateStore);
    event_aggregator_.reset(new EventAggregator(encoder_.get(),
                                                observation_writer_.get(),
                                                local_aggregate_store_.get()));
  }

  // Makes an OccurrenceEvent, passes it to the EventAggregator, and updates an
  // external record of the activity that has been logged to the
  // EventAggregator.
  //
  // metric_report_id: A pair (metric ID, report ID) identifying a report of
  // type UNIQUE_N_DAY_ACTIVES.
  //
  // day_index: The day index for which to log the event.
  //
  // event_type_index: The index of the event type to be logged.
  //
  // aggregation_keys: A map from pairs (metric ID, report ID) to serialized
  // LocalAggregationKeys.
  //
  // logged_activity: A map, external to the LocalAggregateStore, keyed by
  // serialized LocalAggregationKeys. The value at a key is map of event type
  // indices to a set of day indices. This map is used in tests to keep track of
  // the day indices on which at least one event has been logged to the
  // EventAggregator for each LocalAggregationKey and event type index, for use
  // in EventAggregatorTest::CheckAggregateStore().
  bool LogOccurrenceEvent(
      std::pair<uint32_t, uint32_t> metric_report_id, uint32_t day_index,
      uint32_t event_type_index,
      std::map<std::pair<uint32_t, uint32_t>, std::string>* aggregation_keys,
      std::map<std::string, std::map<uint32_t, std::set<uint32_t>>>*
          logged_activity) {
    // Make an OccurrenceEvent proto message.
    auto event = MakeOccurrenceEvent(ga_project_context_->project(),
                                     metric_report_id.first, day_index,
                                     event_type_index);
    // Pass the OccurrenceEvent to the EventAggregator.
    auto status = event_aggregator_->UpdateUniqueActivesAggregation(
        aggregation_keys->at(metric_report_id), &event);
    EXPECT_EQ(kOK, status);
    if (kOK != status) {
      return false;
    }
    // Update the record of logged activity.
    auto key = aggregation_keys->at(metric_report_id);
    if (logged_activity->count(key) == 0) {
      logged_activity->insert(
          std::make_pair(key, std::map<uint32_t, std::set<uint32_t>>({})));
    }
    if (logged_activity->at(key).count(event_type_index) == 0) {
      logged_activity->at(key).insert(
          std::make_pair(event_type_index, std::set<uint32_t>({})));
    }
    (logged_activity->at(key).at(event_type_index)).insert(day_index);
    return true;
  }

  // Given a set of days for which events were logged, together with the
  // LocalAggregationKey and event type index corresponding to each event,
  // checks whether the contents of the LocalAggregateStore are as expected,
  // accounting for any garbage collection.
  //
  // events_logged : The outer map is keyed by serialized
  // LocalAggregationKeys. The value at a serialized LocalAggregationKey is a
  // map of event type indices to a vector of day indices on which at least one
  // event of that event type was logged. This map represents event occurrences
  // since the LocalAggregateStore was created. All day indices should be
  // greater than or equal to |day_store_created| and less than or equal to
  // |current_day_index|.
  //
  // current_day_index: The day index of the current day.
  //
  // day_store_created: The day index of the day when the LocalAggregateStore
  // was created.
  //
  // last_garbage_collected: The most recent day index for which
  // EventAggregator::GarbageCollect was called. Pass the value 0 if the store
  // has never been garbage-collected. It is assumed that no events were logged
  // for day indices strictly before |last_garbage_collected| after garbage
  // collection.
  bool CheckAggregateStore(
      const std::map<std::string, std::map<uint32_t, std::set<uint32_t>>>&
          events_logged,
      uint32_t current_day_index, uint32_t day_store_created,
      uint32_t last_garbage_collected = 0) {
    // Check that the LocalAggregateStore contains no more aggregates than
    // |events_logged| and |last_garbage_collected| should imply.
    //
    // Iterate over the key-value pairs in the LocalAggregateStore.
    for (auto store_pair : local_aggregate_store_->aggregates()) {
      auto store_key = store_pair.first;
      auto aggregates = store_pair.second;
      auto event_type_map = aggregates.by_event_type();
      // Check whether this LocalAggregationKey is in |events_logged|. If not,
      // expect that its by_event_type map is empty.
      if (events_logged.count(store_key) == 0u) {
        EXPECT_TRUE(aggregates.by_event_type().empty());
        if (!aggregates.by_event_type().empty()) {
          return false;
        }
        break;
      }
      auto expected_events = events_logged.at(store_key);
      for (auto event_pair : aggregates.by_event_type()) {
        // Check that this event type index is in |events_logged| under this
        // LocalAggregationKey.
        auto event_type_index = event_pair.first;
        EXPECT_GT(expected_events.count(event_type_index), 0u);
        if (expected_events.count(event_type_index) == 0u) {
          return false;
        }
        auto day_index_map = event_pair.second.by_day_index();
        auto expected_days = expected_events[event_type_index];
        for (auto day_pair : day_index_map) {
          // Check that this day index is in |events_logged| under this
          // LocalAggregationKey and event type index.
          auto day_index = day_pair.first;
          EXPECT_GT(expected_days.count(day_index), 0u);
          if (expected_days.count(day_index) == 0u) {
            return false;
          }
          // Check that the day index is no earlier than is implied by the
          // dates of store creation and garbage collection.
          EXPECT_GE(day_index, EarliestAllowedDayIndex(
                                   aggregates.aggregation_config(),
                                   day_store_created, last_garbage_collected));
          if (day_index < EarliestAllowedDayIndex(
                              aggregates.aggregation_config(),
                              day_store_created, last_garbage_collected)) {
            return false;
          }
        }
      }
    }

    // Check that the LocalAggregateStore contains aggregates for all events in
    // |events_logged|, as long as they are recent enough to have survived any
    // garbage collection.
    //
    // Iterate over |events_logged|.
    for (auto logged_pair : events_logged) {
      auto logged_key = logged_pair.first;
      auto logged_event_map = logged_pair.second;
      // Check that this LocalAggregationKey is in the LocalAggregateStore.
      EXPECT_GT(local_aggregate_store_->aggregates().count(logged_key), 0u);
      if (local_aggregate_store_->aggregates().count(logged_key) == 0u) {
        return false;
      }
      for (auto logged_event_pair : logged_event_map) {
        auto logged_event_type = logged_event_pair.first;
        auto logged_days = logged_event_pair.second;
        auto earliest_allowed =
            EarliestAllowedDayIndex(local_aggregate_store_->aggregates()
                                        .at(logged_key)
                                        .aggregation_config(),
                                    day_store_created, last_garbage_collected);
        // Check whether this event type index is in the LocalAggregateStore
        // under this LocalAggregationKey. If not, check that all day indices
        // for this event type are smaller than the day index of the earliest
        // allowed aggregate.
        if (local_aggregate_store_->aggregates()
                .at(logged_key)
                .by_event_type()
                .count(logged_event_type) == 0u) {
          for (auto day_index : logged_days) {
            EXPECT_LT(day_index, earliest_allowed);
            if (day_index >= earliest_allowed) {
              return false;
            }
          }
          break;
        }
        // Check that all of the day indices in |events_logged| under this
        // LocalAggregationKey and event type index are in the
        // LocalAggregateStore, as long as they are recent enough to have
        // survived any garbage collection. Check that each aggregate has its
        // activity field set to true.
        for (auto logged_day_index : logged_days) {
          if (logged_day_index >= earliest_allowed) {
            EXPECT_GT(local_aggregate_store_->aggregates()
                          .at(logged_key)
                          .by_event_type()
                          .at(logged_event_type)
                          .by_day_index()
                          .count(logged_day_index),
                      0u);
            if (local_aggregate_store_->aggregates()
                    .at(logged_key)
                    .by_event_type()
                    .at(logged_event_type)
                    .by_day_index()
                    .count(logged_day_index) == 0u) {
              return false;
            }
            EXPECT_TRUE(local_aggregate_store_->aggregates()
                            .at(logged_key)
                            .by_event_type()
                            .at(logged_event_type)
                            .by_day_index()
                            .at(logged_day_index)
                            .activity_daily_aggregate()
                            .activity_indicator());
            if (!local_aggregate_store_->aggregates()
                     .at(logged_key)
                     .by_event_type()
                     .at(logged_event_type)
                     .by_day_index()
                     .at(logged_day_index)
                     .activity_daily_aggregate()
                     .activity_indicator()) {
              return false;
            }
          }
        }
      }
    }
    return true;
  }

  // Returns the earliest (smallest) day index for which an aggregate may
  // exist in the LocalAggregateStore for a specified report, accounting for
  // garbage collection.
  //
  // config: the AggregationConfig of the report.
  //
  // day_store_created: the day index on which the LocalAggregateStore was
  // created.
  //
  // last_garbage_collected: the latest (largest) day index for which
  // EventAggregator::GarbageCollect has been called. Pass the value 0 if the
  // store has never been garbage-collected. It is assumed that no events are
  // logged for day indices strictly before |last_garbage_collected| after
  // garbage collection.
  uint32_t EarliestAllowedDayIndex(const AggregationConfig& config,
                                   uint32_t day_store_created,
                                   uint32_t last_garbage_collected = 0u) {
    // If the LocalAggregateStore has never been garbage-collected, then the
    // earliest allowed day index is just the day when the store was created.
    if (last_garbage_collected == 0u) {
      return day_store_created;
    } else {
      // Otherwise, it is the later of:
      // (a) The day index on which the store was created.
      // (b) The day index for which the store was last garbage-collected,
      // minus the largest window size in the report associated to |config|,
      // plus 1.
      uint32_t max_window_size = 1;
      for (auto window_size : config.window_size()) {
        if (window_size > max_window_size) {
          max_window_size = window_size;
        }
      }
      if (last_garbage_collected < (max_window_size + 1)) {
        return day_store_created;
      }
      return (day_store_created <
              (last_garbage_collected - max_window_size + 1))
                 ? (last_garbage_collected - max_window_size + 1)
                 : day_store_created;
    }
  }

  std::unique_ptr<LocalAggregateStore> local_aggregate_store_;
  std::unique_ptr<EventAggregator> event_aggregator_;

  // Maps of serialized LocalAggregationKeys to AggregationConfigs for the GA
  // project and the dogfood project.
  std::map<std::string, AggregationConfig> ga_aggregation_configs_;
  std::map<std::string, AggregationConfig> dogfood_aggregation_configs_;

  // Maps of pairs (metric ID, report ID) to serialized LocalAggregationKeys for
  // the GA project and the dogfood project.
  std::map<std::pair<uint32_t, uint32_t>, std::string> ga_aggregation_keys_;
  std::map<std::pair<uint32_t, uint32_t>, std::string>
      dogfood_aggregation_keys_;

  std::unique_ptr<ProjectContext> ga_project_context_;
  std::unique_ptr<ProjectContext> dogfood_project_context_;

  std::unique_ptr<TestUpdateRecipient> update_recipient_;
  std::unique_ptr<FakeObservationStore> observation_store_;

 private:
  std::unique_ptr<ObservationWriter> observation_writer_;
  std::unique_ptr<Encoder> encoder_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<SystemDataInterface> system_data_;
};

// Tests that an empty LocalAggregateStore is updated with LocalAggregationKeys
// and AggregationConfigs as expected when
// EventAggregator::UpdateAggregationConfigs is called.
TEST_F(EventAggregatorTest, GetNewAggregationConfigs) {
  // Check that the LocalAggregateStore is empty.
  EXPECT_EQ(0u, local_aggregate_store_->aggregates().size());
  // Update the LocalAggregateStore with the AggregationConfigs from the
  // dogfood project.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     dogfood_aggregation_configs_));
  // Check that the LocalAggregateStore now contains the same number of keys
  // as |dogfood_aggregation_configs_|.
  EXPECT_EQ(dogfood_aggregation_configs_.size(),
            local_aggregate_store_->aggregates().size());
  // Check that for each key of the LocalAggregateStore, the
  // aggregation_config field of the corresponding value is equal to the value
  // at that key in |dogfood_aggregation_configs_|.
  for (auto pair : local_aggregate_store_->aggregates()) {
    EXPECT_TRUE(
        MessageDifferencer::Equals(dogfood_aggregation_configs_[pair.first],
                                   pair.second.aggregation_config()));
  }
}

// Tests two assumptions about the behavior of
// EventAggregator::UpdateAggregationConfigs when two projects provide
// configurations to the EventAggregator. These assumptions are:
// (1) If the second project provides a report with a LocalAggregationKey which
// was not provided by the first project, then the EventAggregator accepts the
// new report.
// (2) If the second project provides a report with a
// LocalAggregationKey which was provided by the first project, then the
// EventAggregator rejects the new report, even if its ReportDefinition differs
// from that of existing report with the same LocalAggregationKey.
TEST_F(EventAggregatorTest, UpdateAggregationConfigsWithSameKey) {
  // Provide the LocalAggregateStore with the AggregationConfigs from the
  // dogfood project.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     dogfood_aggregation_configs_));
  // Check that the LocalAggregateStore now contains the same number of keys
  // as |dogfood_aggregation_configs_|.
  EXPECT_EQ(dogfood_aggregation_configs_.size(),
            local_aggregate_store_->aggregates().size());
  // Update the LocalAggregateStore again with the
  // AggregationConfigs from the GA project.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  // Check that the number of keys in the LocalAggregateStore is now equal to
  // the number of distinct pairs (metric ID, report ID) present in
  // kGAMetricDefinitions and kDogfoodMetricDefinitions.
  EXPECT_EQ(4u, local_aggregate_store_->aggregates().size());
  // Check that, for a pair (metric ID, report ID) which occurs in both
  // project's aggregation configurations, the LocalAggregateStore has the
  // less recently added version of the AggregationConfig (i.e., the dogfood
  // project's version) under the corresponding key.
  auto features_active_key =
      dogfood_aggregation_keys_[kFeaturesActiveMetricReportId];
  EXPECT_TRUE(MessageDifferencer::Equals(
      dogfood_aggregation_configs_[features_active_key],
      local_aggregate_store_->aggregates()
          .at(features_active_key)
          .aggregation_config()));
}

// Tests that the LocalAggregateStore is updated as expected when
// EventAggregator::UpdateUniqueActivesAggregation() is called with valid
// arguments: i.e., with a LocalAggregationKey which is a key of the
// LocalAggregateStore, and an Event which is an well-formed OccurrenceEvent.
TEST_F(EventAggregatorTest, AddUniqueActivesAggregates) {
  // Provide the LocalAggregateStore with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;
  // Check that the LocalAggregateStore has no aggregates.
  EXPECT_TRUE(
      CheckAggregateStore(logged_activity, kCurrentDayIndex, kCurrentDayIndex));
  // Update the local aggregates for SomeFeaturesActive_UniqueDevices with an
  // event of type index 1 for the current day index.
  EXPECT_TRUE(LogOccurrenceEvent(kFeaturesActiveMetricReportId,
                                 kCurrentDayIndex, 1, &ga_aggregation_keys_,
                                 &logged_activity));
  // Check that the contents of the LocalAggregateStore are as expected.
  EXPECT_TRUE(
      CheckAggregateStore(logged_activity, kCurrentDayIndex, kCurrentDayIndex));
  // Update the EventAggregator with another event of the same event type
  // index and day index for the same aggregation key, and check that the
  // LocalAggregate store is as expected, i.e., has not changed.
  EXPECT_TRUE(
      CheckAggregateStore(logged_activity, kCurrentDayIndex, kCurrentDayIndex));
  // Log several more events for various reports, event types, and day
  // indices.
  EXPECT_TRUE(LogOccurrenceEvent(kDeviceBootsMetricReportId, kCurrentDayIndex,
                                 0, &ga_aggregation_keys_, &logged_activity));
  EXPECT_TRUE(LogOccurrenceEvent(kFeaturesActiveMetricReportId,
                                 kCurrentDayIndex + 1, 1, &ga_aggregation_keys_,
                                 &logged_activity));
  EXPECT_TRUE(LogOccurrenceEvent(kDeviceBootsMetricReportId,
                                 kCurrentDayIndex + 2, 4, &ga_aggregation_keys_,
                                 &logged_activity));
  // Check that the contents of the LocalAggregateStore are as expected.
  EXPECT_TRUE(
      CheckAggregateStore(logged_activity, kCurrentDayIndex, kCurrentDayIndex));
}

// Tests that EventAggregator::UpdateUniqueActivesAggregation returns
// |kInvalidArguments| when passed a LocalAggregationKey which is not in the
// LocalAggregateStore, and when passed an Event proto message which is not of
// type OccurrenceEvent.
TEST_F(EventAggregatorTest, AddBadEvents) {
  // Provide the LocalAggregateStore with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;
  // Attempt to update a UniqueActivesAggregate with an event for the
  // SomeEventsOccurred_UniqueDevices report, which is not in the GA project's
  // config.
  auto bad_key = MakeOccurrenceEvent(ga_project_context_->project(),
                                     kEventsOccurredMetricReportId.first,
                                     kCurrentDayIndex, 5);
  EXPECT_EQ(kInvalidArguments,
            event_aggregator_->UpdateUniqueActivesAggregation(
                ga_aggregation_keys_[kEventsOccurredMetricReportId], &bad_key));
  // Attempt to update a UniqueActivesAggregate with an event which is not an
  // OccurrenceEvent.
  Event bad_event;
  bad_event.mutable_count_event();
  EXPECT_EQ(
      kInvalidArguments,
      event_aggregator_->UpdateUniqueActivesAggregation(
          ga_aggregation_keys_[kFeaturesActiveMetricReportId], &bad_event));
}

// Tests that the LocalAggregateStore is updated as expected when it is
// garbage-collected after events have been logged for longer than the largest
// aggregation window of any report known to the EventAggregator.
//
// For each locally aggregated metric in the GA project config, logs 3 events
// per day for 35 days (2 with event type index 0, 1 with event type index
// 1), starting on kCurrentDayIndex.  The number 35 was chosen because it is
// larger than the largest window size of any report in the project.
//
// Checks that the LocalAggregateStore is as expected at the end of the day
// with index (kCurrentDayIndex + k), for 0 <= k < 35. Namely, for each
// key in |ga_aggregation_keys_|, there should be (k + 1) entries in the
// by_day_index map under each of event type indices 0 and 1, and no
// entries under the other event type indices.
TEST_F(EventAggregatorTest, GarbageCollect) {
  // Provide the EventAggregator with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;

  for (uint32_t day_index = kCurrentDayIndex; day_index < kCurrentDayIndex + 35;
       day_index++) {
    for (auto pair : ga_aggregation_keys_) {
      // 2 events with event type index 0
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 0,
                                     &ga_aggregation_keys_, &logged_activity));
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 0,
                                     &ga_aggregation_keys_, &logged_activity));
      // 1 event with event type index 1
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 1,
                                     &ga_aggregation_keys_, &logged_activity));
    }
    EXPECT_TRUE(
        CheckAggregateStore(logged_activity, day_index, kCurrentDayIndex));
  }
  EXPECT_EQ(kOK, event_aggregator_->GarbageCollect(kCurrentDayIndex + 34));
  EXPECT_TRUE(CheckAggregateStore(logged_activity, kCurrentDayIndex + 34,
                                  kCurrentDayIndex, kCurrentDayIndex + 34));
}

// Tests that the LocalAggregateStore is updated as expected when it is
// garbage-collected after events have been logged for fewer days than the
// largest aggregation window of any report known to the EventAggregator.

// For each locally aggregated metric in the GA project config, logs 3 events
// per day for 6 days (2 with event type index 0, 1 with event type index
// 1), starting on kCurrentDayIndex. The number 6 was chosen because it is
// smaller than the largest window size of some reports in the project.
//
// Checks that the LocalAggregateStore is as expected at the end of the day
// with index (kCurrentDayIndex + k), for 0 <= k < 6. Namely, for each
// key in |ga_aggregation_keys_|, there should be (k + 1) entries in the
// by_day_index map under each of event type indices 0 and 1, and no
// entries under the other event type indices.
TEST_F(EventAggregatorTest, GarbageCollectEarly) {
  // Provide the EventAggregator with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;

  for (uint32_t day_index = kCurrentDayIndex; day_index < kCurrentDayIndex + 6;
       day_index++) {
    for (auto pair : ga_aggregation_keys_) {
      // 2 events with event type index 0
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 0,
                                     &ga_aggregation_keys_, &logged_activity));
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 0,
                                     &ga_aggregation_keys_, &logged_activity));
      // 1 event with event type index 1
      EXPECT_TRUE(LogOccurrenceEvent(pair.first, day_index, 1,
                                     &ga_aggregation_keys_, &logged_activity));
    }
    EXPECT_TRUE(
        CheckAggregateStore(logged_activity, day_index, kCurrentDayIndex));
  }
  EXPECT_EQ(kOK, event_aggregator_->GarbageCollect(kCurrentDayIndex + 5));
  EXPECT_TRUE(CheckAggregateStore(logged_activity, kCurrentDayIndex + 5,
                                  kCurrentDayIndex, kCurrentDayIndex + 5));
}

// Tests that GenerateObservations() returns a positive status and that the
// expected number of Observations is generated, without any garbage collection.
// Note: The report IDs and of Observations produced by GenerateObservations()
// are checked in the LoggerTest::LoggerTestWithAggregation test class.
// TODO(pesk): Write tests that actually check the values of the
// UniqueActivesObservations generated by the EventAggregator.
//
// For 35 days, logs 2 events each day for the SomeErrorsOccurred_UniqueDevices
// report and 2 events for the SomeFeaturesActive_Unique_Devices report, all
// with event type index 0.
//
// Each day following the first day, calls GenerateObservations() with the day
// index of the previous day. Checks that a positive status is returned and
// that the FakeObservationStore has received the expected number of new
// observations.
//
// The expected number of Observations per day is equal to the sum over all
// locally aggregated reports known to the EventAggregator of the
// |max_event_type_index| of the parent metric times the number of window
// sizes in the report. This EventAggregator knows about exactly those reports
// in the GA project's config, and its expected number of observations per day
// is 18.
TEST_F(EventAggregatorTest, GenerateObservations) {
  // Provide the EventAggregator with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;
  uint32_t expected_obs_per_day = 18;

  for (uint32_t day_index = kCurrentDayIndex; day_index < kCurrentDayIndex + 35;
       day_index++) {
    if (day_index > kCurrentDayIndex) {
      auto num_obs_before = observation_store_->messages_received.size();
      EXPECT_EQ(kOK, event_aggregator_->GenerateObservations(day_index - 1));
      auto num_obs_after = observation_store_->messages_received.size();
      EXPECT_GT(num_obs_after, num_obs_before);
      EXPECT_EQ(expected_obs_per_day, num_obs_after - num_obs_before);
    }
    for (int i = 0; i < 2; i++) {
      EXPECT_TRUE(LogOccurrenceEvent(kErrorsOccurredMetricReportId, day_index,
                                     0, &ga_aggregation_keys_,
                                     &logged_activity));
      EXPECT_TRUE(LogOccurrenceEvent(kFeaturesActiveMetricReportId, day_index,
                                     0, &ga_aggregation_keys_,
                                     &logged_activity));
    }
  }
}

// Tests that GenerateObservations() returns a positive status and that the
// expected number of Observations is generated, in the presence of daily
// garbage collection.
//
// For 35 days, logs 2 events each day for the SomeErrorsOccurred_UniqueDevices
// report and 2 events for the SomeFeaturesActive_Unique_Devices report, all
// with event type index 0.
//
// Each day following the first day, calls GenerateObservations() and then
// GarbageCollect() with the day index of the previous day. Checks that positive
// statuses are returned and that the FakeObservationStore has received the
// expected number of new observations.
//
// The expected number of Observations per day is equal to the sum over all
// locally aggregated reports known to the EventAggregator of the
// |max_event_type_index| of the parent metric times the number of window
// sizes in the report. This EventAggregator knows about exactly those reports
// in the GA project's config, and its expected number of observations per day
// is 18.
TEST_F(EventAggregatorTest, GenerateObservationsWithGarbageCollection) {
  // Provide the EventAggregator with the GA project's configs.
  EXPECT_EQ(kOK, event_aggregator_->UpdateAggregationConfigs(
                     ga_aggregation_configs_));
  std::map<std::string, std::map<uint32_t, std::set<uint32_t>>> logged_activity;
  uint32_t expected_obs_per_day = 18;

  for (uint32_t day_index = kCurrentDayIndex; day_index < kCurrentDayIndex + 35;
       day_index++) {
    if (day_index > kCurrentDayIndex) {
      auto num_obs_before = observation_store_->messages_received.size();
      EXPECT_EQ(kOK, event_aggregator_->GenerateObservations(day_index - 1));
      auto num_obs_after = observation_store_->messages_received.size();
      EXPECT_GT(num_obs_after, num_obs_before);
      EXPECT_EQ(expected_obs_per_day, num_obs_after - num_obs_before);
      EXPECT_EQ(kOK, event_aggregator_->GarbageCollect(day_index - 1));
    }
    for (int i = 0; i < 2; i++) {
      EXPECT_TRUE(LogOccurrenceEvent(kErrorsOccurredMetricReportId, day_index,
                                     0, &ga_aggregation_keys_,
                                     &logged_activity));
      EXPECT_TRUE(LogOccurrenceEvent(kFeaturesActiveMetricReportId, day_index,
                                     0, &ga_aggregation_keys_,
                                     &logged_activity));
    }
  }
}

}  // namespace logger
}  // namespace cobalt
