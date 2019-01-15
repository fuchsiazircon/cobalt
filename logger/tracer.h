// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_TRACER_H_
#define COBALT_LOGGER_TRACER_H_

#include <tuple>
#include <unordered_set>

#include "config/report_definition.pb.h"
#include "logger/event_record.h"
#include "logger/status.h"
#include "util/protected_fields.h"

namespace cobalt {
namespace logger {

typedef std::tuple<uint32_t, uint32_t, uint32_t> key_t;

struct key_hash : public std::unary_function<key_t, std::size_t> {
  std::size_t operator()(const key_t& k) const {
    return std::get<0>(k) ^ std::get<1>(k) ^ std::get<2>(k);
  }
};

class Tracer {
 public:
  Tracer();

  typedef void (*TraceCallback)(const std::string&);

  void StartTrace(uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
                  TraceCallback cb);

  void StopTrace(uint32_t customer_id, uint32_t project_id, uint32_t metric_id);

  void TraceLogFailure(const Status& status, EventRecord* event_record,
                       const ReportDefinition& report);

  void TraceLogSuccess(EventRecord* event_record);
  void TraceUploadOccurred();

 private:
  struct TracerState {
    std::map<key_t, TraceCallback> active_traces;
  };

  std::optional<TraceCallback> GetTrace(
      const util::ProtectedFields<TracerState>::ConstLockedFieldsPtr& locked,
      uint32_t customer_id, uint32_t project_id, uint32_t metric_id);

  std::optional<TraceCallback> GetTrace(
      const util::ProtectedFields<TracerState>::ConstLockedFieldsPtr& locked,
      EventRecord* event_record);

  util::ProtectedFields<TracerState> state_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_TRACER_H_
