// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregation.h"

#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "leveldb/options.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/testing/test_with_files.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/full_registry.cb.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/event_record.h"
#include "src/logger/logger_test_utils.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context_factory.h"
#include "src/observation_store/observation_store_internal.pb.h"
#include "src/pb/metadata_builder.h"
#include "src/registry/project.pb.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/fake_system_data.h"
#include "third_party//googletest/googletest/include/gtest/gtest.h"
#include "third_party/googletest/googlemock/include/gmock/gmock.h"
#include "third_party/leveldb/include/leveldb/db.h"

namespace cobalt::local_aggregation {
using ::testing::Contains;
using ::testing::Not;
using TimeInfo = AggregationProcedure::TimeInfo;

namespace {

std::unique_ptr<CobaltRegistry> GetRegistry(const std::string& cfg_base64 = kCobaltRegistryBase64) {
  std::string bytes;
  if (!absl::Base64Unescape(cfg_base64, &bytes)) {
    LOG(ERROR) << "Unable to decode Base64 String";
    return nullptr;
  }

  auto registry = std::make_unique<CobaltRegistry>();
  if (!registry->ParseFromString(bytes)) {
    LOG(ERROR) << "Unable to parse registry from bytes";
    return nullptr;
  }

  return registry;
}

}  // namespace

class LocalAggregationTest : public util::testing::TestWithFiles {
 private:
  void SetUp() override {
    TestWithFiles::SetUp();
    metadata_builder_ =
        std::make_unique<MetadataBuilder>(&system_data_, system_data_cache_path(), fs());
    encoder_ = std::make_unique<logger::Encoder>(system_data::ClientSecret::GenerateNewSecret(),
                                                 metadata_builder_.get());
  }

 protected:
  std::unique_ptr<LocalAggregation> MakeLocalAggregation(
      const logger::ObservationWriter* observation_writer,
      std::unique_ptr<CobaltRegistry> registry = GetRegistry()) {
    global_project_context_factory_ =
        std::make_unique<logger::ProjectContextFactory>(std::move(registry));
    CobaltConfig cfg = {.local_aggregate_store_dir = local_aggregation_store_path(),
                        .client_secret = system_data::ClientSecret::GenerateNewSecret()};

    return std::make_unique<LocalAggregation>(cfg, global_project_context_factory_.get(),
                                              metadata_builder_.get(), fs(), encoder_.get(),
                                              observation_writer);
  }

  std::shared_ptr<const logger::ProjectContext> GetProjectContext() {
    return global_project_context_factory_->NewProjectContext(kCustomerId, kProjectId);
  }

 private:
  std::unique_ptr<logger::ProjectContextFactory> global_project_context_factory_;
  system_data::FakeSystemData system_data_;
  std::unique_ptr<MetadataBuilder> metadata_builder_;
  std::unique_ptr<logger::Encoder> encoder_;
};

TEST_F(LocalAggregationTest, AddEventWorks) {
  const std::string kExpectedKey =
      absl::StrCat(kCustomerId, "/", kProjectId, "/", kOccurrenceMetricMetricId);

  // Connect to database, and check that kExpectedKey is not present.
  leveldb::DB* db;
  leveldb::Options options;
  options.create_if_missing = true;
  leveldb::Status s = leveldb::DB::Open(options, local_aggregation_store_path(), &db);
  ASSERT_TRUE(s.ok()) << s.ToString();

  std::string value;
  ASSERT_TRUE(db->Get(leveldb::ReadOptions(), kExpectedKey, &value).IsNotFound());
  delete db;

  logger::testing::FakeObservationStore test_writer;
  logger::ObservationWriter observation_writer(&test_writer, nullptr);
  auto aggregation = MakeLocalAggregation(&observation_writer);

  logger::EventRecord record(GetProjectContext(), kOccurrenceMetricMetricId);
  aggregation->AddEvent(record);

  // Delete LocalAggregation, so the database lock is removed.
  aggregation = nullptr;

  // Re-connect to the database and check that kExpectedKey is now present.
  s = leveldb::DB::Open(options, local_aggregation_store_path(), &db);
  ASSERT_TRUE(s.ok()) << s.ToString();

  ASSERT_TRUE(db->Get(leveldb::ReadOptions(), kExpectedKey, &value).ok());
  delete db;
}

TEST_F(LocalAggregationTest, GenerateObservationsWorks) {
  logger::testing::FakeObservationStore test_writer;

  logger::ObservationWriter observation_writer(&test_writer, nullptr);
  auto aggregation = MakeLocalAggregation(&observation_writer);

  logger::EventRecord record(GetProjectContext(), kOccurrenceMetricMetricId);
  record.event()->set_day_index(1);
  record.event()->set_hour_id(1);
  ASSERT_TRUE(aggregation->AddEvent(record).ok());
  ASSERT_TRUE(aggregation->AddEvent(record).ok());
  ASSERT_TRUE(aggregation->AddEvent(record).ok());
  ASSERT_TRUE(aggregation->AddEvent(record).ok());

  aggregation->GenerateAggregatedObservations(TimeInfo::FromHourId(1), TimeInfo::FromHourId(1));

  ASSERT_EQ(test_writer.metadata_received[0]->customer_id(), kCustomerId);
  ASSERT_EQ(test_writer.num_observations_added(), 1);
  std::unique_ptr<observation_store::StoredObservation> last_stored_observation =
      std::move(test_writer.messages_received[0]);
  ASSERT_TRUE(last_stored_observation->has_unencrypted());

  Observation last_observation = last_stored_observation->unencrypted();
  ASSERT_TRUE(last_observation.has_integer());
  ASSERT_GT(last_observation.integer().values_size(), 0);
  ASSERT_EQ(last_observation.integer().values(0).value(), 4);
}

TEST_F(LocalAggregationTest, GenerateAggregatedObservationsFullRegistryPerformanceTest) {
  logger::testing::FakeObservationStore test_writer;

  logger::ObservationWriter observation_writer(&test_writer, nullptr);
  auto aggregation = MakeLocalAggregation(&observation_writer, GetRegistry(full_registry::kConfig));

  aggregation->GenerateAggregatedObservations(TimeInfo::FromHourId(1), TimeInfo::FromHourId(1));
}

}  // namespace cobalt::local_aggregation
