// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/report_master/raw_dump_reports.h"

namespace cobalt {
namespace analyzer {

using store::ObservationStore;

RawDumpReportRowIterator::RawDumpReportRowIterator(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    uint32_t start_day_index, uint32_t end_day_index,
    std::vector<std::string> parts, bool include_system_profiles)
    : customer_id_(customer_id),
      project_id_(project_id),
      metric_id_(metric_id),
      start_day_index_(start_day_index),
      end_day_index_(end_day_index),
      parts_(std::move(parts)),
      include_system_profiles_(include_system_profiles),
      result_index_(-1),
      eof_(false) {}

grpc::Status RawDumpReportRowIterator::Reset() {
  query_response_.reset();
  result_index_ = -1;
  eof_ = false;
  return grpc::Status::OK;
}

grpc::Status RawDumpReportRowIterator::NextRow(const ReportRow** row) {
  // TODO(rudominer) Implement this.
  return grpc::Status::OK;
}

bool RawDumpReportRowIterator::HasMoreRows() {
  // TODO(rudominer) Implement this.
  return false;
}

}  // namespace analyzer
}  // namespace cobalt
