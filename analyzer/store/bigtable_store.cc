// Copyright 2016 The Fuchsia Authors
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

#include "analyzer/store/bigtable_store.h"

#include <glog/logging.h>
#include <google/bigtable/v2/data.pb.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

using google::bigtable::v2::Bigtable;
using google::bigtable::v2::MutateRowRequest;
using google::bigtable::v2::MutateRowResponse;
using google::bigtable::v2::Mutation_SetCell;
using google::bigtable::v2::ReadRowsRequest;
using google::bigtable::v2::ReadRowsResponse;
using google::bigtable::v2::ReadRowsResponse_CellChunk;
using google::bigtable::v2::RowSet;
using google::bigtable::v2::RowRange;
using google::bigtable::admin::v2::BigtableTableAdmin;
using google::bigtable::admin::v2::ColumnFamily;
using google::bigtable::admin::v2::CreateTableRequest;
using google::bigtable::admin::v2::GetTableRequest;
using grpc::ClientContext;
using grpc::ClientReader;

typedef google::bigtable::admin::v2::Table BtTable;

namespace cobalt {
namespace analyzer {
namespace store {

namespace {
static const char kColumnFamilyName[] = "data";

// Don't request more than this many rows in a single read.
static const size_t kMaxRows = 100;
}  // namespace

BigtableStore::BigtableStore(const std::string& table_name)
    : table_name_(table_name) {}

BigtableStore::BigtableStore(std::string table_name,
                             std::shared_ptr<grpc::Channel> grpc_channel)
    : table_name_(std::move(table_name)) {
  bt_ = Bigtable::NewStub(grpc_channel);
}

int BigtableStore::initialize(bool should_init_schema) {
  // TODO(rudominer)
  return 0;
}

std::string BigtableStore::TableName(DataStore::Table table) {
  switch (table) {
    case kObservations:
      return table_name_;

    case kReports:
      return ("TODO(rudominer) Need to support multiple table names.");

    default:
      CHECK(false) << "unexpected table: " << table;
  }
}

Status BigtableStore::WriteRow(DataStore::Table table, DataStore::Row row) {
  MutateRowRequest req;
  req.set_table_name(TableName(table));
  req.mutable_row_key()->swap(row.key);

  for (auto it = row.column_values.begin(); it != row.column_values.end();
       it++) {
    Mutation_SetCell* cell = req.add_mutations()->mutable_set_cell();
    cell->set_family_name(kColumnFamilyName);
    // Note how we copy the map key but swap the map value. It is not possible
    // to swap a map key.
    cell->set_column_qualifier(it->first);
    cell->mutable_value()->swap(it->second);
  }

  ClientContext context;
  MutateRowResponse resp;
  grpc::Status status = bt_->MutateRow(&context, req, &resp);

  if (!status.ok()) {
    // TODO(rudominer) Consider doing a retry here. Consider if this
    // method should be asynchronous.
    LOG(ERROR) << "Error during WriteRow: " << status.error_message();
    return kOperationFailed;
  }

  return kOK;
}

BigtableStore::ReadResponse BigtableStore::ReadRows(
    Table table, std::string start_row_key, bool inclusive,
    std::string limit_row_key, std::vector<std::string> column_names,
    size_t max_rows) {
  ReadRowsRequest req;
  req.set_table_name(TableName(table));

  RowSet* rowset = req.mutable_rows();
  RowRange* row_range = rowset->add_row_ranges();

  if (inclusive) {
    row_range->set_start_key_closed(start_row_key);
  } else {
    row_range->set_start_key_open(start_row_key);
  }
  // TODO(rudominer) Handle limit_row_key = ""
  row_range->set_end_key_open(limit_row_key);

  if (!column_names.empty()) {
    std::string column_filter;
    bool first = true;
    for (auto& column_name : column_names) {
      if (!first) {
        column_filter += "|";
      }
      column_filter += column_name;
      first = false;
    }
    req.mutable_filter()->mutable_column_qualifier_regex_filter()->swap(
        column_filter);
  }

  if (max_rows == 0 || max_rows > kMaxRows) {
    max_rows = kMaxRows;
  }
  req.set_rows_limit(max_rows + 1);

  ClientContext context;
  auto reader(bt_->ReadRows(&context, req));

  ReadResponse read_response;
  read_response.more_available = false;

  ReadRowsResponse resp;
  size_t num_complete_rows_read = 0;
  std::string last_written_column_name = "";
  bool done = false;
  while (reader->Read(&resp) && !done) {
    for (const auto& chunk : resp.chunks()) {
      if (num_complete_rows_read == max_rows) {
        read_response.more_available = true;
        done = true;
        break;
      }
      if (read_response.rows.empty() ||
          read_response.rows.back().key != chunk.row_key()) {
        read_response.rows.emplace_back();
        read_response.rows.back().key = chunk.row_key();
        last_written_column_name = "";
      }
      auto& row = read_response.rows.back();
      std::string& column_name = last_written_column_name;
      if (!chunk.has_qualifier()) {
        DCHECK(!last_written_column_name.empty());
      } else {
        column_name = chunk.qualifier().value();
        last_written_column_name = column_name;
      }
      row.column_values[column_name] =
          row.column_values[column_name] + chunk.value();
      if (chunk.commit_row()) {
        num_complete_rows_read++;
      }
      // TODO(rudominer) Handle chunk.reset_row().
    }
  }

  grpc::Status status = reader->Finish();

  if (!status.ok()) {
    // TODO(rudominer) Consider doing a retry here. Consider if this
    // method should be asynchronous.
    LOG(ERROR) << "Error during ReadRows: " << status.error_message();
    read_response.status = kOperationFailed;
    return read_response;
  }

  read_response.status = kOK;
  return read_response;
}

Status BigtableStore::DeleteRow(Table table, std::string row_key) {
  MutateRowRequest req;
  req.set_table_name(TableName(table));
  req.mutable_row_key()->swap(row_key);
  req.add_mutations()->mutable_delete_from_row();

  ClientContext context;
  MutateRowResponse resp;
  grpc::Status status = bt_->MutateRow(&context, req, &resp);

  if (!status.ok()) {
    // TODO(rudominer) Consider doing a retry here. Consider if this
    // method should be asynchronous.
    LOG(ERROR) << "Error during DeleteRow: " << status.error_message();
    return kOperationFailed;
  }

  return kOK;
}

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
