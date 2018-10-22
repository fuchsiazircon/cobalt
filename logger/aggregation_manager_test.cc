// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/aggregation_manager.h"

#include <chrono>
#include <thread>

#include "./gtest.h"
#include "encoder/client_secret.h"
#include "logger/encoder.h"
#include "logger/logger_test_utils.h"
#include "util/encrypted_message_util.h"
#include "util/posix_file_system.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::SystemDataInterface;
using util::ConsistentProtoStore;
using util::EncryptedMessageMaker;
using util::FileSystem;
using util::PosixFileSystem;

namespace logger {

using testing::FakeObservationStore;
using testing::TestUpdateRecipient;

namespace {

static const size_t kBackupInterval = 1;
static const size_t kGenerateObsInterval = 5;
static const size_t kGcInterval = 10;
static const char kAggregateStoreFilename[] = "aggregate_store_backup";
static const char kObservationHistoryFilename[] = "history_backup";

// A set of MetricDefinitions of type EVENT_OCCURRED, each of which has a
// UNIQUE_N_DAY_ACTIVES report with local_privacy_noise_level set to NONE.
static const char kNoiseFreeUniqueActivesMetricDefinitions[] = R"(
metric {
  metric_name: "DeviceBoots"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 9
  max_event_code: 1
  reports: {
    report_name: "DeviceBoots_UniqueDevices"
    id: 91
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: NONE
    window_size: 1
  }
}

metric {
  metric_name: "FeaturesActive"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 10
  max_event_code: 4
  reports: {
    report_name: "SomeFeaturesActive_UniqueDevices"
    id: 201
    report_type: UNIQUE_N_DAY_ACTIVES
    local_privacy_noise_level: NONE
    window_size: 1
    window_size: 7
    window_size: 30
  }
}

metric {
  metric_name: "EventsOccurred"
  metric_type: EVENT_OCCURRED
  customer_id: 1
  project_id: 1
  id: 11
  max_event_code: 4
  reports: {
    report_name: "SomeEventsOccurred_SimpleCount"
    id: 301
    report_type: SIMPLE_OCCURRENCE_COUNT
    local_privacy_noise_level: NONE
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

)";

}  // namespace

class AggregationManagerTest : public ::testing::Test {
 protected:
  void SetUp() {
    aggregate_store_filename_ = kAggregateStoreFilename;
    history_filename_ = kObservationHistoryFilename;
    aggregate_store_fs_.reset(new PosixFileSystem());
    history_fs_.reset(new PosixFileSystem());
    aggregation_manager_.reset(new AggregationManager(
        aggregate_store_filename_, history_filename_,
        std::move(aggregate_store_fs_), std::move(history_fs_),
        std::chrono::seconds(kBackupInterval),
        std::chrono::seconds(kGenerateObsInterval),
        std::chrono::seconds(kGcInterval)));
  }

  std::string aggregate_store_filename_;
  std::string history_filename_;
  std::unique_ptr<FileSystem> aggregate_store_fs_;
  std::unique_ptr<FileSystem> history_fs_;
  std::chrono::seconds backup_interval_;
  std::chrono::seconds generate_obs_interval_;
  std::chrono::seconds gc_interval_;
  std::unique_ptr<AggregationManager> aggregation_manager_;

  Status UpdateAggregationConfigs() {
    return aggregation_manager_->foo_aggregator_->UpdateAggregationConfigs();
  }

  Status LogUniqueActivesEvent() {
    return aggregation_manager_->foo_aggregator_->LogUniqueActivesEvent();
  }

  void ShutDownWorkerThread() { aggregation_manager_->ShutDown(); }

  bool is_worker_active() { return aggregation_manager_->is_worker_active(); }
};

// TODO: what to test?
// 1. Constructor and destructor
// 2. Start() and Shutdown(). How do I test that a particular thread has exited?
// 3. Counts of logged events, backups, garbage collection, and observation
// generation.
// 4. Test that a failed backup or other task doesn't crash Run()?

// Tests that the constructor and destructor do not crash.
// TODO: also test that the protos are read or not read from backups.
TEST_F(AggregationManagerTest, ConstructAndDestruct) {}

// Constructs an AggregationManager, starts the worker thread and checks that it
// is active, and destructs the AggregationManager without explicitly shutting
// down the worker thread.
TEST_F(AggregationManagerTest, StartWorkerThread) {
  EXPECT_FALSE(is_worker_active());
  std::cout << "Test is starting worker thread...\n";
  aggregation_manager_->Start();
  EXPECT_TRUE(is_worker_active());
}

// Constructs an AggregationManager, starts the worker thread and checks that it
// is active, shuts down the worker thread and checks that it is inactive, and
// then destructs the AggregationManager.
TEST_F(AggregationManagerTest, StartAndShutDownWorkerThread) {
  EXPECT_FALSE(is_worker_active());
  std::cout << "Test is starting worker thread...\n";
  aggregation_manager_->Start();
  EXPECT_TRUE(is_worker_active());
  std::cout << "Test is shutting down worker thread...\n";
  ShutDownWorkerThread();
  EXPECT_FALSE(is_worker_active());
}

TEST_F(AggregationManagerTest, MakeTestAggregationManager) {
  aggregation_manager_->Start();
  std::this_thread::sleep_for(std::chrono::seconds(2));
  UpdateAggregationConfigs();
  std::this_thread::sleep_for(std::chrono::seconds(2));
  LogUniqueActivesEvent();
  LogUniqueActivesEvent();
  std::this_thread::sleep_for(std::chrono::seconds(2));
  LogUniqueActivesEvent();
  std::this_thread::sleep_for(std::chrono::seconds(6));
  LogUniqueActivesEvent();
}

}  // namespace logger
}  // namespace cobalt
