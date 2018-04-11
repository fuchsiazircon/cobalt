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
static const int32_t kMaxRetries = 5;

// A ClearcutLogger sends events to clearcut using a HTTPClient that will
// either be using the fuchsia HTTP backend or something else like Curl.
class ClearcutLogger {
 public:
  ClearcutLogger(const std::string &url, std::unique_ptr<HTTPClient> client);

  // Synchronously uploads the |log_request| with retries.
  Status UploadEventsSync(LogRequest *log_request,
                          int32_t max_retries = kMaxRetries);

  // Uploads the |log_request| in the background with retries.
  std::future<Status> UploadEvents(LogRequest *log_request,
                                   int32_t max_retries = kMaxRetries);

 private:
  // Tries once to upload |log_request|.
  std::future<Status> TryUploadEvents(LogRequest *log_request);

  std::string url_;
  std::unique_ptr<HTTPClient> client_;

  struct MutexProtectedFields {
    std::mutex mutex;

    std::chrono::steady_clock::time_point pause_uploads_until_;
  };

  struct LockedFields {
    explicit LockedFields(MutexProtectedFields *fields)
        : lock(fields->mutex), fields(fields) {}
    std::unique_lock<std::mutex> lock;
    MutexProtectedFields *fields;  // not owned.
  };

  MutexProtectedFields _mutex_protected_fields_do_not_access_directly_;
  std::unique_ptr<LockedFields> lock() {
    return std::unique_ptr<LockedFields>(
        new LockedFields(&_mutex_protected_fields_do_not_access_directly_));
  }
};

}  // namespace clearcut

#endif  // THIRD_PARTY_CLEARCUT_LOGGER_H_
