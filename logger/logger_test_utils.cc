// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger_test_utils.h"

#include <google/protobuf/text_format.h>
#include <google/protobuf/util/message_differencer.h>

#include "./observation.pb.h"
#include "./observation2.pb.h"
#include "algorithms/rappor/rappor_config_helper.h"
#include "algorithms/rappor/rappor_encoder.h"
#include "config/encodings.pb.h"
#include "encoder/client_secret.h"
#include "encoder/encoder.h"
#include "encoder/send_retryer.h"
#include "encoder/shipping_manager.h"
#include "logger/encoder.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using google::protobuf::util::MessageDifferencer;
using rappor::BasicRapporEncoder;
using rappor::RapporConfigHelper;
using util::EncryptedMessageMaker;
using util::MessageDecrypter;

namespace logger {
namespace testing {

bool PopulateMetricDefinitions(const char metric_string[],
                               MetricDefinitions* metric_definitions) {
  google::protobuf::TextFormat::Parser parser;
  return parser.ParseFromString(metric_string, metric_definitions);
}

void PopulateExpectedAggregationParams(
    MetricDefinitions* metric_definitions,
    ExpectedAggregationParams* expected_params) {
  expected_params->daily_num_obs = 0;
  for (const auto& metric : metric_definitions->metric()) {
    switch (metric.metric_type()) {
      case MetricDefinition::EVENT_OCCURRED: {
        for (const auto& report : metric.reports()) {
          switch (report.report_type()) {
            case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
              auto id = MetricReportId(metric.id(), report.id());
              for (const auto& window_size : report.window_size()) {
                expected_params->window_sizes[id].insert(window_size);
              }
              expected_params->num_categories[id] =
                  RapporConfigHelper::BasicRapporNumCategories(metric);
              expected_params->num_obs_per_report[id] =
                  (expected_params->num_categories[id] *
                   report.window_size().size());
              expected_params->daily_num_obs +=
                  expected_params->num_obs_per_report[id];
            }
            default:
              continue;
          }
        }
      }
      default:
        continue;
    }
  }
}

ExpectedActivity MakeNullExpectedActivity(
    ExpectedAggregationParams* expected_params) {
  ExpectedActivity expected_activity;
  for (const auto& report_pair : expected_params->window_sizes) {
    for (const auto& window_size : report_pair.second) {
      for (uint32_t event_type = 0;
           event_type < expected_params->num_categories.at(report_pair.first);
           event_type++) {
        expected_activity[report_pair.first][window_size].push_back(false);
      }
    }
  }
  return expected_activity;
}

bool FetchObservations(std::vector<Observation2>* observations,
                       const std::vector<uint32_t>& expected_report_ids,
                       FakeObservationStore* observation_store,
                       TestUpdateRecipient* update_recipient) {
  CHECK(observations);
  size_t expected_num_received = observations->size();
  CHECK(expected_report_ids.size() == expected_num_received);
  auto num_received = observation_store->messages_received.size();
  EXPECT_EQ(num_received, observation_store->metadata_received.size());
  if (num_received != observation_store->metadata_received.size()) {
    return false;
  }
  EXPECT_EQ(num_received, expected_num_received);
  if (num_received != expected_num_received) {
    return false;
  }
  num_received = update_recipient->invocation_count;
  EXPECT_EQ(num_received, expected_num_received);
  if (num_received != expected_num_received) {
    return false;
  }
  MessageDecrypter message_decrypter("");

  for (auto i = 0u; i < expected_num_received; i++) {
    bool isNull = (observation_store->metadata_received[i].get() == nullptr);
    EXPECT_FALSE(isNull);
    if (isNull) {
      return false;
    }
    EXPECT_EQ(observation_store->metadata_received[i]->report_id(),
              expected_report_ids[i])
        << "i=" << i;
    isNull = (observation_store->messages_received[i].get() == nullptr);
    EXPECT_FALSE(isNull);
    if (isNull) {
      return false;
    }
    bool successfullyDeserialized = message_decrypter.DecryptMessage(
        *(observation_store->messages_received[i]), &(observations->at(i)));
    EXPECT_TRUE(successfullyDeserialized);
    if (!successfullyDeserialized) {
      return false;
    }
    bool has_random_id = !(observations->at(i).random_id().empty());
    EXPECT_TRUE(has_random_id);
    if (!successfullyDeserialized) {
      return false;
    }
  }
  return true;
}

bool FetchSingleObservation(Observation2* observation,
                            uint32_t expected_report_id,
                            FakeObservationStore* observation_store,
                            TestUpdateRecipient* update_recipient) {
  std::vector<Observation2> observations(1);
  std::vector<uint32_t> expected_report_ids;
  expected_report_ids.push_back(expected_report_id);
  if (!FetchObservations(&observations, expected_report_ids, observation_store,
                         update_recipient)) {
    return false;
  }
  *observation = observations[0];
  return true;
}

bool FetchAggregatedObservations(std::vector<Observation2>* observations,
                                 ExpectedAggregationParams* expected_params,
                                 FakeObservationStore* observation_store,
                                 TestUpdateRecipient* update_recipient) {
  size_t expected_num_received = expected_params->daily_num_obs;
  auto num_received = observation_store->messages_received.size();
  EXPECT_EQ(num_received, observation_store->metadata_received.size());
  if (num_received != observation_store->metadata_received.size()) {
    return false;
  }
  EXPECT_EQ(num_received, expected_num_received);
  if (num_received != expected_num_received) {
    return false;
  }
  num_received = update_recipient->invocation_count;
  EXPECT_EQ(num_received, expected_num_received);
  if (num_received != expected_num_received) {
    return false;
  }
  observations->resize(expected_num_received);
  MessageDecrypter message_decrypter("");
  auto expected_obs_by_id = expected_params->num_obs_per_report;
  for (auto i = 0u; i < expected_num_received; i++) {
    bool isNull = (observation_store->metadata_received[i].get() == nullptr);
    EXPECT_FALSE(isNull);
    if (isNull) {
      return false;
    }
    auto metric_report_id =
        MetricReportId(observation_store->metadata_received[i]->metric_id(),
                       observation_store->metadata_received[i]->report_id());
    EXPECT_GE(expected_obs_by_id[metric_report_id], 1u) << "i=" << i;
    expected_obs_by_id[metric_report_id]--;

    isNull = (observation_store->messages_received[i].get() == nullptr);
    EXPECT_FALSE(isNull);
    if (isNull) {
      return false;
    }
    bool successfullyDeserialized = message_decrypter.DecryptMessage(
        *(observation_store->messages_received[i]), &(observations->at(i)));
    EXPECT_TRUE(successfullyDeserialized);
    if (!successfullyDeserialized) {
      return false;
    }
    bool has_random_id = !(observations->at(i).random_id().empty());
    EXPECT_TRUE(has_random_id);
    if (!successfullyDeserialized) {
      return false;
    }
  }
  for (auto iter = expected_obs_by_id.begin(); iter != expected_obs_by_id.end();
       iter++) {
    EXPECT_EQ(0u, iter->second);
  }
  return true;
}

bool CheckNumericEventObservations(
    const std::vector<uint32_t>& expected_report_ids,
    uint32_t expected_event_type_index,
    const std::string expected_component_name, int64_t expected_int_value,
    FakeObservationStore* observation_store,
    TestUpdateRecipient* update_recipient) {
  size_t expected_num_observations = expected_report_ids.size();
  std::vector<Observation2> observations(expected_num_observations);
  if (!FetchObservations(&observations, expected_report_ids, observation_store,
                         update_recipient)) {
    return false;
  }
  for (auto i = 0u; i < expected_num_observations; i++) {
    const auto& numeric_event = observations[i].numeric_event();
    EXPECT_EQ(expected_event_type_index, numeric_event.event_type_index());
    if (expected_event_type_index != numeric_event.event_type_index()) {
      return false;
    }
    if (expected_component_name.empty()) {
      EXPECT_TRUE(numeric_event.component_name_hash().empty());
      if (!numeric_event.component_name_hash().empty()) {
        return false;
      }
    } else {
      EXPECT_EQ(numeric_event.component_name_hash().size(), 32u);
      if (numeric_event.component_name_hash().size() != 32u) {
        return false;
      }
    }
    EXPECT_EQ(expected_int_value, numeric_event.value());
    if (expected_int_value != numeric_event.value()) {
      return false;
    }
  }
  return true;
}

bool CheckUniqueActivesObservations(ExpectedActivity* expected_activity,
                                    ExpectedAggregationParams* expected_params,
                                    FakeObservationStore* observation_store,
                                    TestUpdateRecipient* update_recipient) {
  // Keyed by MetricReportId. The value at an ID is a map keyed by window
  // size. The value of that map at a window size is a map keyed by strings
  // representing Basic RAPPOR-encoded bitvectors, and the value of that map
  // at a string is the expected number of appearances of that string in
  // UniqueActivesObservations for that report ID and window size.
  std::map<MetricReportId, std::map<uint32_t, std::map<std::string, int32_t>>>
      expected_values;

  // Form Basic RAPPOR-encoded bitvectors from the expected activity values
  // and populate |expected_values|.
  BasicRapporConfig basic_rappor_config;
  basic_rappor_config.set_prob_0_becomes_1(0.0);
  basic_rappor_config.set_prob_1_stays_1(1.0);

  for (const auto& report_pair : *expected_activity) {
    basic_rappor_config.mutable_indexed_categories()->set_num_categories(
        expected_params->num_categories[report_pair.first]);
    std::unique_ptr<BasicRapporEncoder> encoder(new BasicRapporEncoder(
        basic_rappor_config, ClientSecret::GenerateNewSecret()));
    for (const auto& window_pair : report_pair.second) {
      for (uint32_t i = 0; i < window_pair.second.size(); i++) {
        BasicRapporObservation basic_rappor_obs;
        if (window_pair.second[i]) {
          ValuePart value;
          value.set_index_value(i);
          encoder->Encode(value, &basic_rappor_obs);
        } else {
          encoder->EncodeNullObservation(&basic_rappor_obs);
        }
        expected_values[report_pair.first][window_pair.first]
                       [basic_rappor_obs.data()]++;
      }
    }
  }
  // Fetch the contents of the ObservationStore and check that the number of
  // Observations for each report ID is as expected.
  std::vector<Observation2> observations;
  if (!FetchAggregatedObservations(&observations, expected_params,
                                   observation_store, update_recipient)) {
    return false;
  }
  // Iterate over |observations| and compare its contents to
  // |expected_values|.
  for (uint32_t i = 0; i < observations.size(); i++) {
    auto obs_id =
        MetricReportId(observation_store->metadata_received[i]->metric_id(),
                       observation_store->metadata_received[i]->report_id());
    uint32_t obs_window_size =
        observations.at(i).unique_actives().window_size();
    if (!observations.at(i).has_unique_actives()) {
      return false;
    }
    if (expected_values.count(obs_id) == 0) {
      return false;
    }
    if (expected_values[obs_id].count(obs_window_size) == 0) {
      return false;
    }
    std::string obs_data =
        observations.at(i).unique_actives().basic_rappor_obs().data();
    if (expected_values[obs_id][obs_window_size].count(obs_data) == 0) {
      return false;
    }
    expected_values[obs_id][obs_window_size][obs_data]--;
  }

  for (const auto& report_pair : expected_values) {
    for (const auto& window_pair : report_pair.second) {
      for (const auto& data_pair : window_pair.second) {
        if (data_pair.second != 0) {
          return false;
        }
      }
    }
  }
  return true;
}

}  // namespace testing
}  // namespace logger
}  // namespace cobalt
