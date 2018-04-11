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

}  // namespace

TEST_F(LoggerTest, BasicClearcutDemoUpload) {
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(1).ok());
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(2).ok());
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(3).ok());
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(4).ok());

  ASSERT_TRUE(SawEventCode(1));
  ASSERT_TRUE(SawEventCode(2));
  ASSERT_TRUE(SawEventCode(3));
  ASSERT_TRUE(SawEventCode(4));
}

TEST_F(LoggerTest, RateLimitingWorks) {
  next_request_wait_millis = 100;
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(100).ok());
  ASSERT_TRUE(SawEventCode(100));

  ASSERT_FALSE(logger->UploadClearcutDemoEvent(150).ok());
  ASSERT_FALSE(SawEventCode(150));

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  ASSERT_FALSE(logger->UploadClearcutDemoEvent(151).ok());
  ASSERT_FALSE(SawEventCode(151));

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  ASSERT_TRUE(logger->UploadClearcutDemoEvent(152).ok());
  ASSERT_TRUE(SawEventCode(152));
}

}  // namespace clearcut

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  google::ParseCommandLineFlags(&argc, &argv, true);
  INIT_LOGGING(argv[0]);
  return RUN_ALL_TESTS();
}
