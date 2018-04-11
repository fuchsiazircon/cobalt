// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_CLEARCUT_STORE_H_
#define THIRD_PARTY_CLEARCUT_STORE_H_

#include <memory>

#include "third_party/clearcut/clearcut.pb.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace clearcut {

using tensorflow_statusor::StatusOr;

class ClearcutStore {
 public:
  ClearcutStore();
  void AddEvent(int32_t log_source, std::unique_ptr<LogEvent> e);
  StatusOr<std::unique_ptr<LogRequest>> GetEvents(int32_t log_source);

 private:
  std::map<int32_t, std::unique_ptr<LogRequest>> log_requests_;
  int64_t time_;
  int64_t uptime_;
};

}  // namespace clearcut

#endif  // THIRD_PARTY_CLEARCUT_STORE_H_
