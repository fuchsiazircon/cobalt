// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "analyzer/store/report_store.h"

#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "./report.pb.h"
#include "analyzer/store/data_store.h"
#include "glog/logging.h"
#include "util/crypto_util/random.h"

using google::protobuf::MessageLite;

namespace cobalt {
namespace analyzer {
namespace store {

namespace {
// We currently do not support reports with more than this many rows.
// TODO(rudominer) Consider supporting arbitrarily large reports. Currently
// we assume all reports fit in memory.
size_t kMaxReportRows = 5000;

// The name of the data column in the report_metadata table
const char kMetadataColumnName[] = "metadata";

// The name of the data column in the report_rows table
const char kReportRowColumnName[] = "report_row";

uint64_t CurrentTimeMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

uint32_t RandomUint32() {
  cobalt::crypto::Random rand;
  return rand.RandomUint32();
}

std::string ToString(const ReportId& report_id) {
  std::ostringstream stream;
  stream << report_id.customer_id() << ":" << report_id.project_id() << ":"
         << report_id.report_config_id() << ":"
         << report_id.start_timestamp_ms() << ":" << report_id.random() << ":"
         << report_id.variable_slice();
  return stream.str();
}

// Parses a protocol buffer message from the bytes in a column of a row.
//
// |report_id| The ReportId from which the data was queried.
//
// |row| The row containing the column. It must have exactly one column.
//
// |column_name| The name of the column within the row containing the data.
//     It must be the name of the unique column within the row.
//
// |error_messge_prefix| If any of the steps fail a LOG(ERROR) message will
//     formed using this as a prefix.
//
// |proto_message| the message into which to parse the data from the column.
Status ParseSingleColumn(const ReportId& report_id, const DataStore::Row& row,
                         const std::string& column_name,
                         const std::string& error_message_prefix,
                         MessageLite* proto_message) {
  if (row.column_values.size() != 1) {
    LOG(ERROR) << error_message_prefix << " for report_id "
               << ToString(report_id)
               << ": expected to receive one column but recieved "
               << row.column_values.size() << " columns.";
    return kOperationFailed;
  }

  auto iter = row.column_values.find(column_name);

  if (iter == row.column_values.end()) {
    LOG(ERROR) << error_message_prefix << " for report_id "
               << ToString(report_id) << ": Column not found: " << column_name;
    return kOperationFailed;
  }

  if (!proto_message->ParseFromString(iter->second)) {
    LOG(ERROR) << error_message_prefix << " for report_id "
               << ToString(report_id) << ": Unable to parse ReportRow";
    return kOperationFailed;
  }
  return kOK;
}

std::string MakeReportRowKey(const ReportId& report_id, uint32_t suffix) {
  // TODO(rudominer): Replace human-readable row key with smaller more efficient
  // representation.
  std::ostringstream stream;
  stream << ToString(report_id) << ":" << suffix;
  return stream.str();
}

}  // namespace

ReportStore::ReportStore(std::shared_ptr<DataStore> store) : store_(store) {}

Status ReportStore::WriteMetadata(const ReportId& report_id,
                                  const ReportMetadata& metadata) {
  std::string serialized_metadata;
  metadata.SerializeToString(&serialized_metadata);

  // Build a Row
  DataStore::Row row;
  row.key = MakeMetadataRowKey(report_id);
  row.column_values[kMetadataColumnName] = std::move(serialized_metadata);

  // Write the Row to the report_metadata table.
  Status status = store_->WriteRow(DataStore::kReportMetadata, std::move(row));
  if (status != kOK) {
    LOG(ERROR) << "Error while attempting to start a new report for report_id "
               << ToString(report_id) << ": WriteRow() "
               << "failed with status=" << status;
    return status;
  }

  return kOK;
}

Status ReportStore::StartNewReport(uint32_t first_day_index,
                                   uint32_t last_day_index, bool requested,
                                   ReportId* report_id) {
  CHECK(report_id);
  // Complete the report_id.
  report_id->set_start_timestamp_ms(CurrentTimeMillis());
  report_id->set_random(RandomUint32());

  // Build a serialized ReportMetadata.
  ReportMetadata metadata;
  metadata.set_status(ReportMetadata::IN_PROGRESS);
  metadata.set_first_day_index(first_day_index);
  metadata.set_last_day_index(last_day_index);
  metadata.set_requested(requested);

  return WriteMetadata(*report_id, metadata);
}

Status ReportStore::StartAssociatedSlice(VariableSlice slice,
                                         ReportId* report_id) {
  ReportMetadata metadata;
  Status status = GetMetadata(*report_id, &metadata);
  if (status != kOK) {
    return status;
  }

  report_id->set_variable_slice(slice);
  status = GetMetadata(*report_id, &metadata);
  if (status != kNotFound) {
    return kAlreadyExists;
  }

  return WriteMetadata(*report_id, metadata);
}

Status ReportStore::EndReport(const ReportId& report_id, bool success,
                              std::string message) {
  ReportMetadata metadata;
  Status status = GetMetadata(report_id, &metadata);
  if (status != kOK) {
    return status;
  }

  metadata.set_status(success ? ReportMetadata::COMPLETED_SUCCESSFULLY
                              : ReportMetadata::TERMINATED);

  metadata.set_info_message(metadata.info_message() + " : " + message);

  return WriteMetadata(report_id, metadata);
}

Status ReportStore::AddReportRow(const ReportId& report_id,
                                 const ReportRow& report_row) {
  if (report_id.start_timestamp_ms() == 0 || report_id.random() == 0) {
    LOG(ERROR) << "Attempt to AddReportRow for incomplete report_id: "
               << ToString(report_id);
    return kInvalidArguments;
  }

  std::string serialized_row;
  if (!report_row.SerializeToString(&serialized_row)) {
    LOG(ERROR) << "Serializing report_row failed";
    return kOperationFailed;
  }

  // Build a Row
  DataStore::Row row;
  row.key = GenerateReportRowKey(report_id);
  row.column_values[kReportRowColumnName] = std::move(serialized_row);

  // Write the Row to the report_rows table.
  Status status = store_->WriteRow(DataStore::kReportRows, std::move(row));
  if (status != kOK) {
    LOG(ERROR) << "Error while attempting to write a report row for report_id "
               << ToString(report_id) << ": WriteRow() "
               << "failed with status=" << status;
    return status;
  }

  return kOK;
}

Status ReportStore::GetMetadata(const ReportId& report_id,
                                ReportMetadata* metadata_out) {
  DataStore::Row row;
  row.key = MakeMetadataRowKey(report_id);
  std::vector<std::string> column_names;
  auto status = store_->ReadRow(DataStore::kReportMetadata, column_names, &row);
  if (status != kOK) {
    LOG(ERROR) << "Error while attempting to get metadata for report_id "
               << ToString(report_id) << ": ReadRow() "
               << "failed with status=" << status;
    return status;
  }

  return ParseSingleColumn(report_id, row, kMetadataColumnName,
                           "Error while attempting to get metadata",
                           metadata_out);
}

// Note(rudominer) For now we assume a report always fits in memory.
Status ReportStore::GetReport(const ReportId& report_id, Report* report_out) {
  CHECK(report_out);
  // Read the ReportMetaData.
  Status status = GetMetadata(report_id, report_out->mutable_metadata());
  if (status != kOK) {
    return status;
  }

  // Read the rows of the report.
  // TODO(rudominer) We really want to read an interval that is closed on the
  // right, but that function is not currently available in the DataStore api.
  std::vector<std::string> column_names;
  auto read_response = store_->ReadRows(
      DataStore::kReportRows, ReportStartRowKey(report_id), true,
      ReportEndRowKey(report_id), std::move(column_names), kMaxReportRows);

  if (read_response.status != kOK) {
    return read_response.status;
  }

  if (read_response.more_available) {
    LOG(ERROR) << "Report contains too many rows to return! "
               << ToString(report_id);
    return kPreconditionFailed;
  }

  // Iterate through the returned DataStore rows. For each returned row...
  for (const DataStore::Row& row : read_response.rows) {
    // parse the ReportRow and add it to report_out.
    auto status =
        ParseSingleColumn(report_id, row, kReportRowColumnName,
                          "Error while reading rows", report_out->add_rows());
    if (status != kOK) {
      return status;
    }
  }
  return kOK;
}

std::string ReportStore::MakeMetadataRowKey(const ReportId& report_id) {
  // TODO(rudominer): Replace human-readable row key with smaller more efficient
  // representation.
  return ToString(report_id);
}

std::string ReportStore::GenerateReportRowKey(const ReportId& report_id) {
  return MakeReportRowKey(report_id, RandomUint32());
}

std::string ReportStore::ReportStartRowKey(const ReportId& report_id) {
  return MakeReportRowKey(report_id, 0);
}

std::string ReportStore::ReportEndRowKey(const ReportId& report_id) {
  return MakeReportRowKey(report_id, UINT32_MAX);
}

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
