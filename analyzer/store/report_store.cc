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

namespace cobalt {
namespace analyzer {
namespace store {

namespace {
// The name of the data column in the report_metadata table
const char kMetadataColumnName[] = "metadata";

uint64_t CurrentTimeMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

uint32_t RandomUint32() {
  cobalt::crypto::Random rand;
  return rand.RandomUint32();
}

}  // namespace

ReportStore::ReportStore(std::shared_ptr<DataStore> store) : store_(store) {}

Status ReportStore::StartNewReport(uint32_t first_day_index,
                                   uint32_t last_day_index, bool requested,
                                   ReportId* report_id) {
  CHECK(report_id);
  // Complete the report_id.
  report_id->set_start_timestamp_millis(CurrentTimeMillis());
  report_id->set_random(RandomUint32());

  // Build a serialized ReportMetadata.
  ReportMetadata metadata;
  metadata.set_status(ReportMetadata::IN_PROGRESS);
  metadata.set_first_day_index(first_day_index);
  metadata.set_last_day_index(last_day_index);
  metadata.set_requested(requested);
  std::string serialized_metadata;
  metadata.SerializeToString(&serialized_metadata);

  // Build a Row
  DataStore::Row row;
  row.key = MakeMetadataRowKey(*report_id);
  row.column_values[kMetadataColumnName] = std::move(serialized_metadata);

  // Write the Row to the report_metadata table.
  Status status = store_->WriteRow(DataStore::kReportMetadata, std::move(row));
  if (status != kOK) {
    return status;
  }

  return kOK;
}

std::string ReportStore::MakeMetadataRowKey(const ReportId& report_id) {
  // We write four ten-digit numbers, plus one twenty-digit number, plus for
  // colons. The string has size 65 to accommodate a trailing null character.
  std::string out(65, 0);

  // TODO(rudominer): Replace human-readable row key with smaller more efficient
  // representation.
  std::snprintf(&out[0], out.size(), "%.10u:%.10u:%.10u:%.20lu:%.10u",
                report_id.customer_id(), report_id.project_id(),
                report_id.report_config_id(),
                report_id.start_timestamp_millis(), report_id.random());

  // Discard the trailing null character.
  out.resize(64);

  return out;
}

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
