// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1_1/local_aggregation.h"

#include <time.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "src/lib/util/clock.h"
#include "src/lib/util/testing/test_with_files.h"
#include "src/local_aggregation_1_1/testing/report_all_test_registry_default_system_profile_selection.cb.h"
#include "src/local_aggregation_1_1/testing/report_all_test_registry_with_report_all_set.cb.h"
#include "src/local_aggregation_1_1/testing/test_registry.cb.h"
#include "src/logger/event_record.h"
#include "src/logger/logger_test_utils.h"
#include "src/logger/observation_writer.h"
#include "src/logger/project_context_factory.h"
#include "src/observation_store/observation_store_internal.pb.h"
#include "src/pb/metadata_builder.h"
#include "src/public/lib/registry_identifiers.h"
#include "src/system_data/client_secret.h"
#include "src/system_data/fake_system_data.h"

namespace cobalt::local_aggregation {
using ::testing::Contains;
using ::testing::Not;
using TimeInfo = util::TimeInfo;

namespace {

// Start 9th January 2014 at 10 minutes after 7PM, UTC.
std::tm kStartingTime = {
    .tm_sec = 0,
    .tm_min = 10,
    .tm_hour = 19,
    .tm_mday = 9,    // 2nd
    .tm_mon = 0,     // January
    .tm_year = 114,  // 2014
};
const std::chrono::time_point<std::chrono::system_clock> kStartingTimePoint =
    std::chrono::system_clock::from_time_t(timegm(&kStartingTime));

std::unique_ptr<CobaltRegistry> GetRegistry(const std::string& registryBase64) {
  std::string bytes;
  if (!absl::Base64Unescape(registryBase64, &bytes)) {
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
    global_project_context_factory_ =
        std::make_unique<logger::ProjectContextFactory>(GetRegistry(kCobaltRegistryBase64));
    mock_clock_ =
        std::make_unique<util::IncrementingSystemClock>(std::chrono::system_clock::duration(0));
    mock_clock_->set_time(kStartingTimePoint);
    validated_clock_ = std::make_unique<util::FakeValidatedClock>(mock_clock_.get());
    validated_clock_->SetAccurate(true);
    metadata_builder_ = std::make_unique<MetadataBuilder>(&system_data_, validated_clock_.get(),
                                                          system_data_cache_path(), fs());
    metadata_builder_->SnapshotSystemData();
    test_writer_ = std::make_unique<logger::testing::FakeObservationStore>();
    observation_writer_ = std::make_unique<logger::ObservationWriter>(test_writer_.get(), nullptr);
  }

 protected:
  std::unique_ptr<LocalAggregation> MakeLocalAggregation() {
    CobaltConfig cfg = {.local_aggregate_store_dir = local_aggregation_store_path(),
                        .client_secret = system_data::ClientSecret::GenerateNewSecret()};

    return std::make_unique<LocalAggregation>(cfg, global_project_context_factory_.get(),
                                              metadata_builder_.get(), fs(),
                                              observation_writer_.get());
  }

  void OverrideRegistry(const std::string& registryBase64) {
    global_project_context_factory_ =
        std::make_unique<logger::ProjectContextFactory>(GetRegistry(registryBase64));
  }

  std::shared_ptr<const logger::ProjectContext> GetProjectContext() {
    return global_project_context_factory_->NewProjectContext(
        lib::CustomerIdentifier(kCustomerId).ForProject(kProjectId));
  }

  void VerifyStoredIntegerObservation(int observation_num, lib::ReportIdentifier report,
                                      uint32_t day_index, int expected_count) {
    ObservationMetadata* metadata = test_writer_->metadata_received[observation_num].get();
    EXPECT_EQ(metadata->customer_id(), report.customer_id());
    EXPECT_EQ(metadata->project_id(), report.project_id());
    EXPECT_EQ(metadata->metric_id(), report.metric_id());
    EXPECT_EQ(metadata->report_id(), report.report_id());
    EXPECT_EQ(metadata->day_index(), day_index);
    observation_store::StoredObservation* stored_observation =
        test_writer_->messages_received[observation_num].get();
    ASSERT_TRUE(stored_observation->has_unencrypted());
    ASSERT_TRUE(stored_observation->unencrypted().has_integer());
    ASSERT_EQ(stored_observation->unencrypted().integer().values_size(), 1);
    EXPECT_EQ(stored_observation->unencrypted().integer().values(0).value(), expected_count);
  }

  system_data::FakeSystemData system_data_;
  std::unique_ptr<logger::testing::FakeObservationStore> test_writer_;
  std::unique_ptr<logger::ObservationWriter> observation_writer_;
  std::unique_ptr<util::IncrementingSystemClock> mock_clock_;

 private:
  std::unique_ptr<logger::ProjectContextFactory> global_project_context_factory_;
  std::unique_ptr<util::FakeValidatedClock> validated_clock_;
  std::unique_ptr<MetadataBuilder> metadata_builder_;
};

TEST_F(LocalAggregationTest, AddEventWorks) {
  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();

  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Not(Contains(absl::StrCat(kOccurrenceMetricMetricId))));

  auto record = logger::EventRecord::MakeEventRecord(GetProjectContext(), kOccurrenceMetricMetricId)
                    .ValueOrDie();
  record->event()->mutable_occurrence_event();
  aggregation->AddEvent(*record);

  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Contains(absl::StrCat(kOccurrenceMetricMetricId)));
}

TEST_F(LocalAggregationTest, DisableWorks) {
  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();
  aggregation->Disable(true);

  // Check that the no data is present.
  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Not(Contains(absl::StrCat(kOccurrenceMetricMetricId))));

  auto record = logger::EventRecord::MakeEventRecord(GetProjectContext(), kOccurrenceMetricMetricId)
                    .ValueOrDie();
  record->event()->mutable_occurrence_event();
  aggregation->AddEvent(*record);

  // Check that the data still isn't present.
  ASSERT_THAT(fs()->ListFiles(absl::StrCat(local_aggregation_store_path(), "/", kCustomerId, "/",
                                           kProjectId))
                  .ConsumeValueOrDie(),
              Not(Contains(absl::StrCat(kOccurrenceMetricMetricId))));
}

TEST_F(LocalAggregationTest, GenerateObservationsWorks) {
  std::shared_ptr<const logger::ProjectContext> project_context = GetProjectContext();
  lib::MetricIdentifier metric_id =
      project_context->Identifier().ForMetric(kOccurrenceMetricMetricId);
  const MetricDefinition* metric = project_context->GetMetric(kOccurrenceMetricMetricId);
  // This test assumes that this metric has no reports with added privacy.
  for (const ReportDefinition& report : metric->reports()) {
    ASSERT_EQ(ReportDefinition::NO_ADDED_PRIVACY, report.privacy_level());
  }

  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();

  // Before any events occur, aggregation run happens, no observations are generated.
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_EQ(test_writer_->num_observations_added(), 0);

  // 10 minutes later, 4 events occur.
  mock_clock_->increment_by(std::chrono::minutes(10));
  std::unique_ptr<logger::EventRecord> record =
      logger::EventRecord::MakeEventRecord(project_context, kOccurrenceMetricMetricId).ValueOrDie();
  record->event()->mutable_occurrence_event()->set_count(1);
  time_t now = std::chrono::system_clock::to_time_t(mock_clock_->now());
  uint32_t day_index = cobalt::util::TimeToDayIndex(now, record->metric()->time_zone_policy());
  record->event()->set_day_index(day_index);
  record->event()->set_hour_id(
      cobalt::util::TimeToHourId(now, record->metric()->time_zone_policy()));
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());

  // 50 minutes later (1 hour from the previous run) at 8:10PM, aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(50));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // 2 observations created, for fleetwide_occurrence_counts_report and hourly_device_histograms.
  ASSERT_EQ(test_writer_->num_observations_added(), 2);
  VerifyStoredIntegerObservation(
      0, metric_id.ForReport(kOccurrenceMetricFleetwideOccurrenceCountsReportReportId), day_index,
      4);
  VerifyStoredIntegerObservation(
      1, metric_id.ForReport(kOccurrenceMetricHourlyDeviceHistogramsReportId), day_index, 4);

  // An hour later at 9:10PM, no more events, next aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(60));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // Still only the original 2 observations created.
  ASSERT_EQ(test_writer_->num_observations_added(), 2);

  // 45 minutes later, 2 more events occur.
  mock_clock_->increment_by(std::chrono::minutes(45));
  now = std::chrono::system_clock::to_time_t(mock_clock_->now());
  record->event()->set_day_index(day_index);
  record->event()->set_hour_id(
      cobalt::util::TimeToHourId(now, record->metric()->time_zone_policy()));
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());

  // 15 minutes later (1 hour from the previous run) at 10:10PM, aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(15));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // 2 new observations created, this time with an incremental count of 2.
  ASSERT_EQ(test_writer_->num_observations_added(), 4);
  VerifyStoredIntegerObservation(
      2, metric_id.ForReport(kOccurrenceMetricFleetwideOccurrenceCountsReportReportId), day_index,
      2);
  VerifyStoredIntegerObservation(
      3, metric_id.ForReport(kOccurrenceMetricHourlyDeviceHistogramsReportId), day_index, 2);

  // An hour later at 11:10PM, no more events, next aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(60));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // Still only the expected 4 observations created.
  ASSERT_EQ(test_writer_->num_observations_added(), 4);

  // An hour later at 12:10AM (after midnight UTC), daily event aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(60));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // 6 new observations are created, one for each of the UNIQUE_DEVICE_COUNTS reports.
  ASSERT_EQ(test_writer_->num_observations_added(), 10);
  VerifyStoredIntegerObservation(
      4, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsReport1DayReportId), day_index, 1);
  VerifyStoredIntegerObservation(
      5, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsReport7DaysReportId), day_index, 1);
  VerifyStoredIntegerObservation(
      6, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectFirstReport1DayReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      7, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectFirstReport7DaysReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      8, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectMostCommonReport1DayReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      9,
      metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectMostCommonReport7DaysReportId),
      day_index, 1);

  // The next day, no events occur so all 23 hourly aggregation runs create no new observations.
  for (int i = 1; i <= 23; i++) {
    mock_clock_->increment_by(std::chrono::minutes(60));
    aggregation->GenerateAggregatedObservations(
        util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
        util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
    ASSERT_EQ(test_writer_->num_observations_added(), 10);
  }

  // Finally, at 12:10AM (just after midnight UTC), daily event aggregation run happens.
  mock_clock_->increment_by(std::chrono::minutes(60));
  aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));

  // 3 new observations are created for the next day, only for the 7-day window
  // UNIQUE_DEVICE_COUNTS reports.
  ASSERT_EQ(test_writer_->num_observations_added(), 13);
  day_index += 1;
  VerifyStoredIntegerObservation(
      10, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsReport7DaysReportId), day_index,
      1);
  VerifyStoredIntegerObservation(
      11, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectFirstReport7DaysReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      12,
      metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectMostCommonReport7DaysReportId),
      day_index, 1);
}

TEST_F(LocalAggregationTest, GenerateObservationsWriterFailures) {
  std::shared_ptr<const logger::ProjectContext> project_context = GetProjectContext();
  lib::MetricIdentifier metric_id =
      project_context->Identifier().ForMetric(kOccurrenceMetricMetricId);
  const MetricDefinition* metric = project_context->GetMetric(kOccurrenceMetricMetricId);
  // This test assumes that this metric has no reports with added privacy.
  for (const ReportDefinition& report : metric->reports()) {
    ASSERT_EQ(ReportDefinition::NO_ADDED_PRIVACY, report.privacy_level());
  }

  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();

  // Before any events occur, aggregation run happens, no observations are generated.
  Status status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_EQ(status.error_code(), StatusCode::OK);
  ASSERT_EQ(test_writer_->num_observations_added(), 0);

  // 10 minutes later, 4 events occur.
  mock_clock_->increment_by(std::chrono::minutes(10));
  std::unique_ptr<logger::EventRecord> record =
      logger::EventRecord::MakeEventRecord(project_context, kOccurrenceMetricMetricId).ValueOrDie();
  record->event()->mutable_occurrence_event()->set_count(1);
  time_t now = std::chrono::system_clock::to_time_t(mock_clock_->now());
  uint32_t day_index = cobalt::util::TimeToDayIndex(now, record->metric()->time_zone_policy());
  record->event()->set_day_index(day_index);
  record->event()->set_hour_id(
      cobalt::util::TimeToHourId(now, record->metric()->time_zone_policy()));
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());

  // 50 minutes later (1 hour from the previous run) at 8:10PM, aggregation run happens.
  // But errors occur in the writing to the ObservationStore.
  test_writer_->SetFailCalls(true);
  mock_clock_->increment_by(std::chrono::minutes(50));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_NE(status.error_code(), StatusCode::OK);
  ASSERT_EQ(test_writer_->num_observations_added(), 0);

  // An hour later at 9:10PM, no more events, next aggregation run happens.
  // The previously aggregated events should be retried. This time the writing succeeds.
  test_writer_->SetFailCalls(false);
  mock_clock_->increment_by(std::chrono::minutes(60));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_EQ(status.error_code(), StatusCode::OK);

  // 2 observations created, for fleetwide_occurrence_counts_report and hourly_device_histograms.
  ASSERT_EQ(test_writer_->num_observations_added(), 2);
  VerifyStoredIntegerObservation(
      0, metric_id.ForReport(kOccurrenceMetricFleetwideOccurrenceCountsReportReportId), day_index,
      4);
  VerifyStoredIntegerObservation(
      1, metric_id.ForReport(kOccurrenceMetricHourlyDeviceHistogramsReportId), day_index, 4);

  // 45 minutes later, 2 more events occur.
  mock_clock_->increment_by(std::chrono::minutes(45));
  now = std::chrono::system_clock::to_time_t(mock_clock_->now());
  record->event()->set_day_index(day_index);
  record->event()->set_hour_id(
      cobalt::util::TimeToHourId(now, record->metric()->time_zone_policy()));
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());

  // 15 minutes later (1 hour from the previous run) at 10:10PM, aggregation run happens.
  // But errors occur again in the writing to the ObservationStore.
  test_writer_->SetFailCalls(true);
  mock_clock_->increment_by(std::chrono::minutes(15));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_NE(status.error_code(), StatusCode::OK);
  ASSERT_EQ(test_writer_->num_observations_added(), 2);

  // 30 minutes later, 1 more event occurs.
  mock_clock_->increment_by(std::chrono::minutes(30));
  now = std::chrono::system_clock::to_time_t(mock_clock_->now());
  record->event()->set_day_index(day_index);
  record->event()->set_hour_id(
      cobalt::util::TimeToHourId(now, record->metric()->time_zone_policy()));
  ASSERT_TRUE(aggregation->AddEvent(*record).ok());

  // 30 minutes later at 11:10PM, next aggregation run happens, but still fails.
  mock_clock_->increment_by(std::chrono::minutes(30));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_NE(status.error_code(), StatusCode::OK);
  ASSERT_EQ(test_writer_->num_observations_added(), 2);

  // An hour later at 12:10AM (after midnight UTC), daily event aggregation run happens and fails.
  mock_clock_->increment_by(std::chrono::minutes(60));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_NE(status.error_code(), StatusCode::OK);
  ASSERT_EQ(test_writer_->num_observations_added(), 2);

  // An hour later at 1:10AM (after midnight UTC), now aggregation succeeds, both daily and hourly.
  test_writer_->SetFailCalls(false);
  mock_clock_->increment_by(std::chrono::minutes(60));
  status = aggregation->GenerateAggregatedObservations(
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::UTC),
      util::TimeInfo::FromTimePointPrevious(mock_clock_->now(), MetricDefinition::LOCAL));
  ASSERT_EQ(status.error_code(), StatusCode::OK);

  // 8 total new observations created.
  // 4 new hourly observations created, 2 with an incremental count of 2, 2 with count of 1.
  // 6 new daily observations are created, one for each of the UNIQUE_DEVICE_COUNTS reports.
  ASSERT_EQ(test_writer_->num_observations_added(), 12);
  VerifyStoredIntegerObservation(
      2, metric_id.ForReport(kOccurrenceMetricFleetwideOccurrenceCountsReportReportId), day_index,
      2);
  VerifyStoredIntegerObservation(
      3, metric_id.ForReport(kOccurrenceMetricFleetwideOccurrenceCountsReportReportId), day_index,
      1);
  VerifyStoredIntegerObservation(
      4, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsReport1DayReportId), day_index, 1);
  VerifyStoredIntegerObservation(
      5, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsReport7DaysReportId), day_index, 1);
  VerifyStoredIntegerObservation(
      6, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectFirstReport1DayReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      7, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectFirstReport7DaysReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      8, metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectMostCommonReport1DayReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      9,
      metric_id.ForReport(kOccurrenceMetricUniqueDeviceCountsSelectMostCommonReport7DaysReportId),
      day_index, 1);
  VerifyStoredIntegerObservation(
      10, metric_id.ForReport(kOccurrenceMetricHourlyDeviceHistogramsReportId), day_index, 2);
  VerifyStoredIntegerObservation(
      11, metric_id.ForReport(kOccurrenceMetricHourlyDeviceHistogramsReportId), day_index, 1);
}

// TODO(fxbug.dev/87271): Re-enable once REPORT_ALL is re-implemented.
TEST_F(LocalAggregationTest, DISABLED_MigrateToReportAll) {
  OverrideRegistry(report_all_test::default_system_profile_selection::kRegistryBase64);
  std::shared_ptr<const logger::ProjectContext> project_context = GetProjectContext();
  system_data_.SetChannel(absl::StrCat("Channel 1"));

  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();

  {
    auto record =
        logger::EventRecord::MakeEventRecord(
            project_context,
            report_all_test::default_system_profile_selection::kOccurrenceMetricReportAllMetricId)
            .ValueOrDie();
    record->event()->mutable_occurrence_event()->set_count(1);
    record->event()->set_day_index(1);
    record->event()->set_hour_id(1);

    system_data_.SetChannel(absl::StrCat("Channel 1"));
    ASSERT_TRUE(aggregation->AddEvent(*record).ok());
    system_data_.SetChannel(absl::StrCat("Channel 2"));
    ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  }

  OverrideRegistry(report_all_test::with_report_all_set::kRegistryBase64);
  project_context = GetProjectContext();
  aggregation = MakeLocalAggregation();
  {
    auto record = logger::EventRecord::MakeEventRecord(
                      project_context,
                      report_all_test::with_report_all_set::kOccurrenceMetricReportAllMetricId)
                      .ValueOrDie();
    record->event()->mutable_occurrence_event()->set_count(1);
    record->event()->set_day_index(1);
    record->event()->set_hour_id(1);

    system_data_.SetChannel(absl::StrCat("Channel 1"));
    ASSERT_TRUE(aggregation->AddEvent(*record).ok());
    system_data_.SetChannel(absl::StrCat("Channel 2"));
    ASSERT_TRUE(aggregation->AddEvent(*record).ok());
  }

  aggregation->GenerateAggregatedObservations(TimeInfo::FromDayIndex(1), TimeInfo::FromDayIndex(1));

  EXPECT_EQ(test_writer_->num_observations_added(), 2);
  EXPECT_EQ(test_writer_->metadata_received[0]->customer_id(), kCustomerId);
  size_t i = 0;
  for (const std::unique_ptr<observation_store::StoredObservation>& obs :
       test_writer_->messages_received) {
    ASSERT_TRUE(obs->has_unencrypted());

    Observation observation = obs->unencrypted();
    ASSERT_TRUE(observation.has_integer());
    ASSERT_GT(observation.integer().values_size(), 0);
    std::string chan = test_writer_->metadata_received[i]->system_profile().channel();
    if (chan == "Channel 1") {
      // The first two metrics will be logged to the non partitioned data portion. When the
      // migration happens, those two will be moved to whatever value the SystemProfile currently
      // holds. Thus 2 ungrouped + 1 grouped = 3
      EXPECT_EQ(observation.integer().values(0).value(), 3);
    } else if (chan == "Channel 2") {
      EXPECT_EQ(observation.integer().values(0).value(), 1);
    } else {
      FAIL() << "Saw unexpected channel name: " << chan;
    }
    ++i;
  }
}

// TODO(fxbug.dev/87271): Re-enable once REPORT_ALL is re-implemented.
TEST_F(LocalAggregationTest, DISABLED_ReportAllWorks) {
  const int32_t kNumPartitions = 15;
  OverrideRegistry(report_all_test::with_report_all_set::kRegistryBase64);
  std::shared_ptr<const logger::ProjectContext> project_context = GetProjectContext();

  std::unique_ptr<LocalAggregation> aggregation = MakeLocalAggregation();

  auto record =
      logger::EventRecord::MakeEventRecord(
          project_context, report_all_test::with_report_all_set::kOccurrenceMetricReportAllMetricId)
          .ValueOrDie();
  record->event()->mutable_occurrence_event()->set_count(1);
  record->event()->set_day_index(1);
  record->event()->set_hour_id(1);
  for (int32_t i = 1; i <= kNumPartitions; i++) {
    for (int32_t j = i; j <= kNumPartitions; j++) {
      system_data_.SetChannel(absl::StrCat("Channel ", j));
      ASSERT_TRUE(aggregation->AddEvent(*record).ok());
    }
  }

  aggregation->GenerateAggregatedObservations(TimeInfo::FromDayIndex(1), TimeInfo::FromDayIndex(1));

  ASSERT_EQ(test_writer_->num_observations_added(), kNumPartitions);
  ASSERT_EQ(test_writer_->metadata_received[0]->customer_id(), kCustomerId);
  size_t i = 0;
  for (const std::unique_ptr<observation_store::StoredObservation>& obs :
       test_writer_->messages_received) {
    ASSERT_TRUE(obs->has_unencrypted());

    Observation observation = obs->unencrypted();
    ASSERT_TRUE(observation.has_integer());
    ASSERT_GT(observation.integer().values_size(), 0);

    std::string channel = test_writer_->metadata_received[i]->system_profile().channel();
    int channel_number = std::stoi(channel.substr(channel.find(' ')));
    ASSERT_EQ(observation.integer().values(0).value(), channel_number);
    ++i;
  }
}

}  // namespace cobalt::local_aggregation
