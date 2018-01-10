// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "analyzer/report_master/report_rows.h"
#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

ReportRowVectorIterator::ReportRowVectorIterator(
    const std::vector<ReportRow>* rows)
    : rows_(rows) {
  CHECK(rows);
  pos_ = rows_->begin();
}

ReportRowVectorIterator::ReportRowVectorIterator(
    const std::vector<ReportRow> rows)
    : owned_rows_(std::move(rows)), rows_(&owned_rows_), pos_(rows_->begin()) {}

grpc::Status ReportRowVectorIterator::Reset() {
  pos_ = rows_->begin();
  return grpc::Status::OK;
}

grpc::Status ReportRowVectorIterator::NextRow(const ReportRow** row) {
  if (!row) {
    return grpc::Status(grpc::INVALID_ARGUMENT, "row is NULL");
  }
  if (pos_ == rows_->end()) {
    return grpc::Status(grpc::NOT_FOUND, "EOF");
  }
  *row = &(*pos_++);
  return grpc::Status::OK;
}

bool ReportRowVectorIterator::HasMoreRows() { return pos_ != rows_->end(); }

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

}  // namespace analyzer
}  // namespace cobalt
