// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregation.h"

#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/testing/test_with_files.h"
#include "src/local_aggregation_1.1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1.1/testing/test_registry.cb.h"
#include "src/logger/event_record.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context_factory.h"
#include "src/pb/metadata_builder.h"
#include "src/registry/project.pb.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/fake_system_data.h"
#include "third_party//googletest/googletest/include/gtest/gtest.h"
#include "third_party/googletest/googlemock/include/gmock/gmock.h"

namespace cobalt::local_aggregation {
using ::testing::Contains;
using ::testing::Not;
using TimeInfo = AggregationProcedure::TimeInfo;

namespace {

std::unique_ptr<CobaltRegistry> GetRegistry() {
  std::string bytes;
  if (!absl::Base64Unescape(kCobaltRegistryBase64, &bytes)) {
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
    MakeTestFolder();
    global_project_context_factory_ =
        std::make_unique<logger::ProjectContextFactory>(GetRegistry());
    metadata_builder_ =
        std::make_unique<MetadataBuilder>(&system_data_, system_data_cache_path(), fs());
    encoder_ = std::make_unique<logger::Encoder>(system_data::ClientSecret::GenerateNewSecret(),
                                                 metadata_builder_.get());
  }

 public:
  std::unique_ptr<LocalAggregation> MakeLocalAggregation(
      const logger::ObservationWriter* observation_writer) {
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

class TestObservationStoreWriter : public observation_store::ObservationStoreWriterInterface {
 public:
  explicit TestObservationStoreWriter(
      std::function<void(std::unique_ptr<observation_store::StoredObservation>,
                         std::unique_ptr<ObservationMetadata>)>
          watcher)
      : watcher_(std::move(watcher)) {}

  StoreStatus StoreObservation(std::unique_ptr<observation_store::StoredObservation> observation,
                               std::unique_ptr<ObservationMetadata> metadata) override {
    watcher_(std::move(observation), std::move(metadata));
    return StoreStatus::kOk;
  }

 private:
  std::function<void(std::unique_ptr<observation_store::StoredObservation>,
                     std::unique_ptr<ObservationMetadata>)>
      watcher_;
};

TEST_F(LocalAggregationTest, AddEventWorks) {
  TestObservationStoreWriter test_writer(
      [](std::unique_ptr<observation_store::StoredObservation> observation,
         std::unique_ptr<ObservationMetadata> metadata) {});
  logger::ObservationWriter observation_writer(&test_writer, nullptr);
  auto aggregation = MakeLocalAggregation(&observation_writer);

  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Not(Contains(absl::StrCat(kOccurrenceMetricMetricId))));

  logger::EventRecord record(GetProjectContext(), kOccurrenceMetricMetricId);
  aggregation->AddEvent(record);

  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Contains(absl::StrCat(kOccurrenceMetricMetricId)));
}

TEST_F(LocalAggregationTest, GenerateObservationsWorks) {
  std::unique_ptr<ObservationMetadata> last_metadata;
  std::unique_ptr<Observation> last_observation;
  TestObservationStoreWriter test_writer(
      [&last_metadata, &last_observation](
          std::unique_ptr<observation_store::StoredObservation> observation,
          std::unique_ptr<ObservationMetadata> metadata) {
        if (metadata->report_id() == kOccurrenceMetricFleetwideOccurrenceCountsReportReportId) {
          last_metadata = std::move(metadata);
          if (observation->has_unencrypted()) {
            last_observation = std::unique_ptr<Observation>(observation->release_unencrypted());
            LOG(INFO) << last_observation->integer().values_size();
          }
        }
      });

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

  ASSERT_EQ(last_metadata->customer_id(), kCustomerId);
  ASSERT_TRUE(last_observation);
  ASSERT_TRUE(last_observation->has_integer());
  ASSERT_GT(last_observation->integer().values_size(), 0);
  ASSERT_EQ(last_observation->integer().values(0).value(), 4);
}

}  // namespace cobalt::local_aggregation
