// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "src/lib/util/datetime_util.h"
#include "src/lib/util/hash.h"
#include "src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h"
#include "src/local_aggregation_1_1/aggregation_procedures/testing/test_aggregation_procedure.h"
#include "src/local_aggregation_1_1/testing/test_registry.cb.h"
#include "src/logger/project_context_factory.h"

namespace cobalt::local_aggregation {

using ::testing::Contains;

class AtLeastOnceStringAggregationProcedureTest : public testing::TestAggregationProcedure {
 protected:
  void AddStringEventsForDay(uint32_t day_index, uint32_t num_event_codes,
                             const std::vector<std::string>& strings, uint64_t system_profile_hash,
                             AggregationProcedure* procedure, ReportAggregate* aggregate) {
    std::unique_ptr<logger::EventRecord> record =
        MakeEventRecord(util::TimeInfo::FromDayIndex(day_index));

    StringEvent* event = record->event()->mutable_string_event();
    event->add_event_code(0);

    for (int i = 0; i < num_event_codes; i++) {
      event->set_event_code(0, i);
      for (const std::string& str : strings) {
        event->set_string_value(str);
        procedure->UpdateAggregate(*record, aggregate, system_profile_hash,
                                   util::FromUnixSeconds(util::DayIndexToUnixSeconds(day_index)));
      }
    }
  }
};

TEST_F(AtLeastOnceStringAggregationProcedureTest, UpdateAggregate1DayReport) {
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(
      kStringMetricMetricId, kStringMetricUniqueDeviceStringCountsReport1DayReportIndex);

  ReportAggregate report_aggregate;
  const uint32_t kDayIndex = 10000;
  const uint32_t kNumEventCodes = 2;
  const uint64_t system_profile_hash = 2222ULL;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  EXPECT_EQ(report_aggregate.daily().by_day_index().at(kDayIndex).string_hashes_size(),
            kTestStrings.size());
  ASSERT_TRUE(report_aggregate.daily().by_day_index().contains(kDayIndex));
  ASSERT_EQ(report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates_size(),
            1u);
  const SystemProfileAggregate& system_profile_agg =
      report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates(0);
  ASSERT_EQ(system_profile_agg.system_profile_hash(), system_profile_hash);

  for (uint32_t i = 0; i < kNumEventCodes; i++) {
    ASSERT_EQ(system_profile_agg.by_event_code(i).event_codes(0), i);
    ASSERT_EQ(system_profile_agg.by_event_code(i).data().unique_strings().unique_strings().size(),
              kTestStrings.size());
  }
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, GenerateObservation1DayReport) {
  uint32_t metric_id = kStringMetricMetricId;
  int report_index = kStringMetricUniqueDeviceStringCountsReport1DayReportIndex;
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(metric_id, report_index);

  const uint32_t kNumEventCodes = 7;
  ASSERT_GE(GetReportDef(metric_id, report_index).event_vector_buffer_max(), kNumEventCodes);

  const uint64_t system_profile_hash = 2222ULL;
  const uint32_t kDayIndex = 10000;
  util::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
      "Aenean feugiat consectetur vestibulum.",
      "Integer a ullamcorper dolor.",
      "Praesent vel nulla quis metus consectetur aliquam sed ut felis.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
      procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();

  ASSERT_EQ(observations.size(), 1u);
  EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
  ASSERT_TRUE(observations[0].observation->has_string_histogram());
  const StringHistogramObservation& histogram = observations[0].observation->string_histogram();
  ASSERT_EQ(histogram.string_histograms_size(), kNumEventCodes);

  std::vector<std::string> expected_hashes;
  expected_hashes.reserve(kTestStrings.size());
  for (const std::string& string : kTestStrings) {
    expected_hashes.push_back(util::FarmhashFingerprint(string));
  }

  for (const IndexHistogram& value : histogram.string_histograms()) {
    for (int i = 0; i < value.bucket_indices_size(); i++) {
      ASSERT_EQ(value.bucket_counts(i), 1);

      ASSERT_THAT(expected_hashes, Contains(histogram.string_hashes(value.bucket_indices(i))));
    }
  }

  // Check that obsolete aggregates get cleaned up.
  procedure->ObservationsCommitted(&report_aggregate, time_info, system_profile_hash);
  ASSERT_EQ(report_aggregate.daily().by_day_index_size(), 0);
  EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(kDayIndex));

  // Check that calling observation generation the next day generates no observation.
  time_info.day_index++;
  observations_or = procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  observations = observations_or.ConsumeValueOrDie();
  EXPECT_EQ(observations.size(), 0u);
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, GenerateObservation1DayReportExpedited) {
  uint32_t metric_id = kExpeditedStringMetricMetricId;
  int report_index = kExpeditedStringMetricUniqueDeviceStringCountsReport1DayReportIndex;
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(metric_id, report_index);

  const uint32_t kNumEventCodes = 7;
  ASSERT_GE(GetReportDef(metric_id, report_index).event_vector_buffer_max(), kNumEventCodes);

  const uint64_t system_profile_hash = 2222ULL;
  const uint32_t kDayIndex = 10000;
  util::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
      procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();

  ASSERT_EQ(observations.size(), 1u);
  EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
  ASSERT_TRUE(observations[0].observation->has_string_histogram());
  const StringHistogramObservation& histogram = observations[0].observation->string_histogram();
  ASSERT_EQ(histogram.string_histograms_size(), kNumEventCodes);

  std::vector<std::string> expected_hashes;
  expected_hashes.reserve(kTestStrings.size());
  for (const std::string& string : kTestStrings) {
    expected_hashes.push_back(util::FarmhashFingerprint(string));
  }

  for (const IndexHistogram& value : histogram.string_histograms()) {
    for (int i = 0; i < value.bucket_indices_size(); i++) {
      ASSERT_EQ(value.bucket_counts(i), 1);

      ASSERT_THAT(expected_hashes, Contains(histogram.string_hashes(value.bucket_indices(i))));
    }
  }

  // Check that aggregates get marked as sent and don't get cleaned up while they are still needed
  // that day.
  procedure->ObservationsCommitted(&report_aggregate, time_info, system_profile_hash);
  ASSERT_NE(report_aggregate.daily().by_day_index_size(), 0);
  EXPECT_TRUE(report_aggregate.daily().by_day_index().contains(kDayIndex));
  EXPECT_EQ(report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates_size(),
            1U);
  const SystemProfileAggregate& system_profile_agg =
      report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates(0);

  for (int i = 0; i < kNumEventCodes; ++i) {
    for (const auto& [index, unique_string] :
         system_profile_agg.by_event_code(i).data().unique_strings().unique_strings()) {
      EXPECT_EQ(unique_string.last_day_index(), kDayIndex);
    }
  }

  // Check that calling observation generation again for the same day generates no observation.
  observations_or = procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  observations = observations_or.ConsumeValueOrDie();
  ASSERT_EQ(observations.size(), 1u);
  EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
  EXPECT_EQ(observations[0].observation, nullptr);

  // Check that calling observation generation the next day generates no observation.
  time_info.day_index++;
  observations_or = procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  observations = observations_or.ConsumeValueOrDie();
  EXPECT_EQ(observations.size(), 0u);

  // Check that obsolete aggregates get cleaned up the next day.
  procedure->ObservationsCommitted(&report_aggregate, time_info, system_profile_hash);
  EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(kDayIndex));
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, GenerateObservation7DaysReport) {
  uint32_t metric_id = kStringMetricMetricId;
  int report_index = kStringMetricUniqueDeviceStringCountsReport7DaysReportIndex;
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(metric_id, report_index);

  const uint32_t kNumEventCodes = 7;
  ASSERT_GE(GetReportDef(metric_id, report_index).event_vector_buffer_max(), kNumEventCodes);

  const uint64_t system_profile_hash = 2222ULL;
  const uint32_t kDayIndex = 10000;
  util::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  std::vector<std::string> expected_hashes;
  expected_hashes.reserve(kTestStrings.size());
  for (const std::string& string : kTestStrings) {
    expected_hashes.push_back(util::FarmhashFingerprint(string));
  }

  for (int i = 0; i < 7; i++) {
    time_info.day_index = kDayIndex + i;
    lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
        procedure->GenerateObservations(time_info, &report_aggregate);
    ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
    std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();

    ASSERT_EQ(observations.size(), 1u);
    EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
    ASSERT_TRUE(observations[0].observation->has_string_histogram());
    const StringHistogramObservation& histogram = observations[0].observation->string_histogram();
    ASSERT_EQ(histogram.string_histograms_size(), kNumEventCodes);

    for (const IndexHistogram& value : histogram.string_histograms()) {
      for (int j = 0; j < value.bucket_indices_size(); j++) {
        ASSERT_EQ(value.bucket_counts(j), 1);

        ASSERT_THAT(expected_hashes, Contains(histogram.string_hashes(value.bucket_indices(j))));
      }
    }

    // Check that obsolete aggregates get cleaned up.
    procedure->ObservationsCommitted(&report_aggregate, time_info, system_profile_hash);
    // No data for days beyond the 7-day window.
    EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(time_info.day_index - 6));
    // Days in the 7-day window that had events continue to contain data until the last day when it
    // is cleaned up.
    if (time_info.day_index - 6 != kDayIndex) {
      ASSERT_TRUE(report_aggregate.daily().by_day_index().contains(kDayIndex))
          << "day_index: " << time_info.day_index;
      ASSERT_EQ(
          report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates_size(),
          1u);
      const SystemProfileAggregate& system_profile_agg =
          report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates(0);
      EXPECT_EQ(system_profile_agg.system_profile_hash(), system_profile_hash);
      EXPECT_EQ(system_profile_agg.by_event_code_size(), kNumEventCodes);
    }
    // Days that had no events contain no data.
    for (uint32_t day = time_info.day_index - 5; day < kDayIndex; ++day) {
      EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(day));
    }
    for (uint32_t day = kDayIndex + 1; day <= time_info.day_index; ++day) {
      EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(day));
    }
  }

  // After 7 days the observation is no longer generated.
  time_info.day_index = kDayIndex + 7;
  lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
      procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();
  EXPECT_EQ(observations.size(), 0u);
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, GenerateObservation7DaysReportExpedited) {
  uint32_t metric_id = kExpeditedStringMetricMetricId;
  int report_index = kExpeditedStringMetricUniqueDeviceStringCountsReport7DaysReportIndex;
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(metric_id, report_index);

  const uint32_t kNumEventCodes = 7;
  ASSERT_GE(GetReportDef(metric_id, report_index).event_vector_buffer_max(), kNumEventCodes);

  const uint64_t system_profile_hash = 2222ULL;
  const uint32_t kDayIndex = 10000;
  util::TimeInfo time_info;
  time_info.day_index = kDayIndex;

  ReportAggregate report_aggregate;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  std::vector<std::string> expected_hashes;
  expected_hashes.reserve(kTestStrings.size());
  for (const std::string& string : kTestStrings) {
    expected_hashes.push_back(util::FarmhashFingerprint(string));
  }

  for (int i = 0; i < 7; i++) {
    time_info.day_index = kDayIndex + i;
    lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
        procedure->GenerateObservations(time_info, &report_aggregate);
    ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
    std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();

    ASSERT_EQ(observations.size(), 1u);
    EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
    ASSERT_TRUE(observations[0].observation->has_string_histogram());
    const StringHistogramObservation& histogram = observations[0].observation->string_histogram();
    ASSERT_EQ(histogram.string_histograms_size(), kNumEventCodes);

    for (const IndexHistogram& value : histogram.string_histograms()) {
      for (int j = 0; j < value.bucket_indices_size(); j++) {
        ASSERT_EQ(value.bucket_counts(j), 1);

        ASSERT_THAT(expected_hashes, Contains(histogram.string_hashes(value.bucket_indices(j))));
      }
    }

    // Check that aggregates get marked as sent and don't get cleaned up while they are still needed
    // that day.
    procedure->ObservationsCommitted(&report_aggregate, time_info, system_profile_hash);
    // No data for days beyond the 7-day window.
    EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(time_info.day_index - 7));
    // Days in the 7-day window that had events continue to contain data.
    ASSERT_TRUE(report_aggregate.daily().by_day_index().contains(kDayIndex));
    ASSERT_EQ(
        report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates_size(), 1u);
    const SystemProfileAggregate& system_profile_agg =
        report_aggregate.daily().by_day_index().at(kDayIndex).system_profile_aggregates(0);
    EXPECT_EQ(system_profile_agg.system_profile_hash(), system_profile_hash);
    EXPECT_EQ(system_profile_agg.by_event_code_size(), kNumEventCodes);
    // Days that had no events contain no data.
    for (uint32_t day = time_info.day_index - 6; day < kDayIndex; ++day) {
      EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(day));
    }
    for (uint32_t day = kDayIndex + 1; day <= time_info.day_index; ++day) {
      EXPECT_FALSE(report_aggregate.daily().by_day_index().contains(day));
    }

    // Check that calling observation generation again for the same day generates no observation.
    observations_or = procedure->GenerateObservations(time_info, &report_aggregate);
    ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
    observations = observations_or.ConsumeValueOrDie();
    ASSERT_EQ(observations.size(), 1u);
    EXPECT_EQ(observations[0].system_profile_hash, system_profile_hash);
    EXPECT_EQ(observations[0].observation, nullptr);
  }

  // After 7 days the observation is no longer generated.
  time_info.day_index = kDayIndex + 7;
  lib::statusor::StatusOr<std::vector<ObservationAndSystemProfile>> observations_or =
      procedure->GenerateObservations(time_info, &report_aggregate);
  ASSERT_EQ(observations_or.status().error_code(), StatusCode::OK);
  std::vector<ObservationAndSystemProfile> observations = observations_or.ConsumeValueOrDie();
  EXPECT_EQ(observations.size(), 0u);
}

TEST_F(AtLeastOnceStringAggregationProcedureTest, RejectExcessStrings) {
  std::unique_ptr<AggregationProcedure> procedure = GetProcedureFor(
      kStringMetricMetricId, kStringMetricUniqueDeviceStringCountsReport1DayReportIndex);

  ReportAggregate report_aggregate;
  const uint32_t kDayIndex = 10000;
  const uint32_t kNumEventCodes = 10;
  const uint64_t system_profile_hash = 2222ULL;
  const std::vector<std::string> kTestStrings = {
      "Nunc dictum justo ac arcu.",
      "Suspendisse ullamcorper mi vel pulvinar dictum.",
      "Aenean feugiat consectetur vestibulum.",
      "Integer a ullamcorper dolor.",
      "Praesent vel nulla quis metus consectetur aliquam sed ut felis.",
      "Integer quis tortor commodo, rutrum risus.",
      "Nam consectetur velit ac sollicitudin tempus.",
      "Integer ultricies libero quis suscipit lobortis.",
      "Aenean bibendum egestas risus auctor tincidunt.",
      "Sed sit amet scelerisque neque.",
      "Pellentesque dictum quam nec lectus sagittis interdum.",
  };
  AddStringEventsForDay(kDayIndex, kNumEventCodes, kTestStrings, system_profile_hash,
                        procedure.get(), &report_aggregate);

  EXPECT_LT(report_aggregate.daily().by_day_index().at(kDayIndex).string_hashes_size(),
            kTestStrings.size());

  for (uint32_t i = 0; i < kNumEventCodes; i++) {
    ASSERT_LT(report_aggregate.daily()
                  .by_day_index()
                  .at(kDayIndex)
                  .system_profile_aggregates(0)
                  .by_event_code(i)
                  .data()
                  .unique_strings()
                  .unique_strings()
                  .size(),
              kTestStrings.size());
  }
}

}  // namespace cobalt::local_aggregation
