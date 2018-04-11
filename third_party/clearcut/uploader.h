// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_CLEARCUT_LOGGER_H_
#define THIRD_PARTY_CLEARCUT_LOGGER_H_

#include <chrono>
#include <memory>
#include <vector>

#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/clearcut/http_client.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace clearcut {

static const int32_t kClearcutDemoSource = 177;
static const int32_t kFuchsiaClientType = 17;
static const int32_t kMaxRetries = 5;

template <class Fields>
class ProtectedFields {
 private:
  struct LockedFields {
    explicit LockedFields(std::mutex *mutex, Fields *fields)
        : lock(*mutex), fields(fields) {}
    std::unique_lock<std::mutex> lock;
    Fields *fields;  // not owned.
  };

 public:
  ProtectedFields() : fields_(std::make_unique<Fields>()) {}
  ProtectedFields(std::unique_ptr<Fields> fields)
      : fields_(std::move(fields)) {}
  ProtectedFields(const Fields &fields)
      : fields_(std::make_unique<Fields>(fields)) {}
  std::unique_ptr<LockedFields> lock() {
    return std::unique_ptr<LockedFields>(
        new LockedFields(&mutex_, fields_.get()));
  }

 private:
  std::mutex mutex_;
  std::unique_ptr<Fields> fields_;
};

// A ClearcutUploader sends events to clearcut using the given HTTPClient.
class ClearcutUploader {
 public:
  ClearcutUploader(const std::string &url, std::unique_ptr<HTTPClient> client,
                   int64_t upload_timeout = 0);

  // Uploads the |log_request| synchronously with retries.
  inline Status UploadEventsSync(LogRequest *log_request,
                                 int32_t max_retries = kMaxRetries) {
    return UploadEvents(log_request, max_retries).get();
  }

  // Uploads the |log_request| in the background with retries.
  std::future<Status> UploadEvents(LogRequest *log_request,
                                   int32_t max_retries = kMaxRetries);

 private:
  // Tries once to upload |log_request|.
  Status TryUploadEvents(LogRequest *log_request,
                         std::chrono::steady_clock::time_point deadline);

  const std::string url_;
  const std::unique_ptr<HTTPClient> client_;
  const int64_t upload_timeout_;

  struct LoggerFields {
    // When we get a next_request_wait_millis from the clearcut server, we set
    // this value to now() + next_request_wait_millis.
    std::chrono::steady_clock::time_point pause_uploads_until_;
  };

  ProtectedFields<LoggerFields> fields_;
};

}  // namespace clearcut

#endif  // THIRD_PARTY_CLEARCUT_LOGGER_H_
