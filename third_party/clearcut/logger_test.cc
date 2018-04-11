// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <chrono>
#include <thread>

#include "third_party/clearcut/logger.h"

#include "./gtest.h"
#include "./logging.h"
#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/gflags/include/gflags/gflags.h"

namespace clearcut {

namespace {

static std::set<uint32_t> seen_event_codes;
static std::unique_ptr<ClearcutLogger> logger;
static uint64_t next_request_wait_millis;

class TestHTTPClient : public HTTPClient {
 public:
  std::future<StatusOr<HTTPResponse>> Post(HTTPRequest request) {
    LogRequest req;
    req.ParseFromString(request.body);
    for (auto event : req.log_event()) {
      seen_event_codes.insert(event.event_code());
    }

    HTTPResponse response;
    LogResponse resp;
    if (next_request_wait_millis != -1) {
      resp.set_next_request_wait_millis(next_request_wait_millis);
    }
    resp.SerializeToString(&response.response);

    std::promise<StatusOr<HTTPResponse>> response_promise;
    response_promise.set_value(response);

    return response_promise.get_future();
  }
};

class LoggerTest : public ::testing::Test {
  void SetUp() {
    seen_event_codes = {};
    next_request_wait_millis = -1;
    logger = std::make_unique<ClearcutLogger>(
        "http://test.com", std::make_unique<TestHTTPClient>());
  }
};

bool SawEventCode(uint32_t event_code) {
  return seen_event_codes.find(event_code) != seen_event_codes.end();
}

std::unique_ptr<LogEvent> MakeClearcutDemoEvent(uint32_t event_code) {
  auto event = std::make_unique<LogEvent>();
  event->set_event_code(event_code);
  return event;
}

}  // namespace

TEST_F(LoggerTest, BasicClearcutDemoUpload) {
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(1)).ok());
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(2)).ok());
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(3)).ok());
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(4)).ok());
  ASSERT_TRUE(logger->UploadEvents(kClearcutDemoSource).ok());

  ASSERT_TRUE(SawEventCode(1));
  ASSERT_TRUE(SawEventCode(2));
  ASSERT_TRUE(SawEventCode(3));
  ASSERT_TRUE(SawEventCode(4));
}

TEST_F(LoggerTest, RateLimitingWorks) {
  next_request_wait_millis = 100;
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(100)).ok());
  ASSERT_TRUE(logger->UploadEvents(kClearcutDemoSource).ok());
  ASSERT_TRUE(SawEventCode(100));

  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(150)).ok());
  // With no pause, the second upload should fail.
  ASSERT_FALSE(logger->UploadEvents(kClearcutDemoSource).ok());
  ASSERT_FALSE(SawEventCode(150));

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(151)).ok());
  // We haven't waited long enough yet.
  ASSERT_FALSE(logger->UploadEvents(kClearcutDemoSource).ok());
  ASSERT_FALSE(SawEventCode(151));

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  ASSERT_TRUE(
      logger->AddEvent(kClearcutDemoSource, MakeClearcutDemoEvent(152)).ok());
  // Now it should work.
  ASSERT_TRUE(logger->UploadEvents(kClearcutDemoSource).ok());

  // And none of the events were lost.
  ASSERT_TRUE(SawEventCode(150));
  ASSERT_TRUE(SawEventCode(151));
  ASSERT_TRUE(SawEventCode(152));
}

}  // namespace clearcut

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  google::ParseCommandLineFlags(&argc, &argv, true);
  INIT_LOGGING(argv[0]);
  return RUN_ALL_TESTS();
}
