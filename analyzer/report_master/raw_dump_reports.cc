// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "analyzer/report_master/raw_dump_reports.h"
#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

using store::ObservationStore;

RawDumpReportRowIterator::RawDumpReportRowIterator(
    uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
    uint32_t report_config_id, uint32_t start_day_index, uint32_t end_day_index,
    std::vector<std::string> parts, bool include_system_profiles)
    : customer_id_(customer_id),
      project_id_(project_id),
      metric_id_(metric_id),
      report_config_id_(report_config_id),
      start_day_index_(start_day_index),
      end_day_index_(end_day_index),
      parts_(std::move(parts)),
      include_system_profiles_(include_system_profiles),
      have_query_response_(false),
      result_index_(-1),
      eof_(false) {}

grpc::Status RawDumpReportRowIterator::Reset() {
  have_query_response_ = false;
  result_index_ = -1;
  eof_ = false;
  return grpc::Status::OK;
}

grpc::Status RawDumpReportRowIterator::NextRow(const ReportRow** row) {
  if (HasMoreRows()) {
    auto status = RawDump(&query_response_.results[++result_index_]);
    if (!status.ok()) {
      return status;
    }
    *row = &next_row_;
    return grpc::Status::OK;
  }
  if (query_response_.status != store::kOK) {
    return grpc::Status(grpc::INTERNAL,
                        "QueryObservations() returned error status.");
  }
  return grpc::Status(grpc::NOT_FOUND, "eof");
}

bool RawDumpReportRowIterator::HasMoreRows() {
  if (eof_) {
    return false;
  }
  if (!have_query_response_) {
    QueryObservations("");
  }
  if (query_response_.status != store::kOK) {
    return false;
  }
  int query_attempt = 0;
  while (result_index_ + 1 >= query_response_.results.size()) {
    if (query_response_.pagination_token.empty()) {
      eof_ = true;
      return false;
    }
    QueryObservations(query_response_.pagination_token);
    if (query_response_.status != store::kOK) {
      return false;
    }
    if (++query_attempt == 10) {
      LOG(ERROR) << "QueryObservations() returned OK and a non-empty "
                    "pagination token, "
                    "but zero rows, 10 times.";
      query_response_.status = store::kOperationFailed;
      return false;
    }
    result_index_ = -1;
  }
  return true;
}

void RawDumpReportRowIterator::QueryObservations(std::string pagination_token) {
  static const size_t kMaxResultsPerQuery = 1000;
  query_response_ = observation_store_->QueryObservations(
      customer_id_, project_id_, metric_id_, start_day_index_, end_day_index_,
      parts_, include_system_profiles_, kMaxResultsPerQuery, pagination_token);
  if (query_response_.status != store::kOK) {
    LOG(ERROR) << "QueryObservations() returned error status: "
               << query_response_.status << "for metric: (" << customer_id_
               << ", " << project_id_ << ", " << metric_id_
               << "); report_config_id=" << report_config_id_;
  }
  have_query_response_ = true;
}

grpc::Status RawDumpReportRowIterator::RawDump(
    ObservationStore::QueryResult* query_result) {
  // TODO(rudominer) Finish implementing this.
  next_row_.Clear();
  RawDumpReportRow* row = next_row_.mutable_raw_dump();
  if (parts_.empty()) {
    std::ostringstream stream;
    stream
        << "ReportConfig " << report_config_id_
        << " is a RawDump report but it did not specify any variables to dump.";
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INVALID_ARGUMENT, message);
  }
  return grpc::Status::OK;
}

}  // namespace analyzer
}  // namespace cobalt
