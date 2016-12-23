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

#include "analyzer/store/bigtable_store.h"

#include <glog/logging.h>

#include <string>
#include <utility>

#include "third_party/googletest/googletest/include/gtest/gtest.h"

using google::bigtable::v2::Bigtable;
using grpc::ClientContext;
using google::bigtable::admin::v2::BigtableTableAdmin;
using google::bigtable::admin::v2::ColumnFamily;
using google::bigtable::admin::v2::CreateTableRequest;
using google::bigtable::admin::v2::GetTableRequest;

typedef google::bigtable::admin::v2::Table BtTable;

namespace cobalt {
namespace analyzer {
namespace store {

namespace {
static const char* kBtEmulatorUrl = "localhost:9000";
static const char* kTableParent =
    "projects/PROJECT_NAME/instances/INSTANCE_NAME";
static const char* kTableId = "TABLE_NAME";
static const char* kTableName =
    "projects/PROJECT_NAME/instances/INSTANCE_NAME/tables/TABLE_NAME";

// Generates a row key string based on the given |index|.
std::string RowKeyString(uint32_t index) {
  std::string out(14, 0);
  std::snprintf(&out[0], out.size(), "row%.10u", index);
  return out;
}

// Generates a column name string based on the given |colum_index|.
std::string ColumnNameString(uint32_t column_index) {
  std::string out(17, 0);
  std::snprintf(&out[0], out.size(), "column%.10u", column_index);
  return out;
}

// Generates a value string based on the given |row_index| and |colum_index|.
std::string ValueString(uint32_t row_index, uint32_t column_index) {
  std::string out(27, 0);
  std::snprintf(&out[0], out.size(), "value%.10u:%.10u", row_index,
                column_index);
  return out;
}

std::vector<std::string> MakeColumnNames(int num_columns) {
  std::vector<std::string> column_names;
  for (int column_index = 0; column_index < num_columns; column_index++) {
    column_names.push_back(ColumnNameString(column_index));
  }
  return column_names;
}

int InitSchema() {
  auto stub = BigtableTableAdmin::NewStub(
      grpc::CreateChannel(kBtEmulatorUrl, grpc::InsecureChannelCredentials()));
  ClientContext get_ctx;

  GetTableRequest get_req;
  BtTable get_resp;
  get_req.set_name(kTableName);

  // if the table exists, do nothing
  grpc::Status get_s = stub->GetTable(&get_ctx, get_req, &get_resp);
  if (get_s.ok()) return 0;

  // otherwise, create the table
  LOG(INFO) << "Couldn't find table: " << get_s.error_message();
  LOG(INFO) << "Creating the observations table.";

  CreateTableRequest create_req;
  BtTable create_resp;

  create_req.set_parent(kTableParent);
  create_req.set_table_id(kTableId);

  // setup columns.
  BtTable* create_req_tab = create_req.mutable_table();
  (*create_req_tab->mutable_column_families())["data"] = ColumnFamily();

  // do request.
  ClientContext create_ctx;
  grpc::Status create_s =
      stub->CreateTable(&create_ctx, create_req, &create_resp);

  if (!create_s.ok()) {
    LOG(ERROR) << "Can't create table: " << create_s.error_message();
    return -1;
  }

  return 0;
}

BigtableStore* NewBigTableStore() {
  return new BigtableStore(
      kTableName,
      grpc::CreateChannel(kBtEmulatorUrl, grpc::InsecureChannelCredentials()));
}

void AddRows(int num_columns, int num_rows) {
  EXPECT_EQ(0, InitSchema());
  std::unique_ptr<BigtableStore> bigtable_store(NewBigTableStore());
  std::vector<std::string> column_names = MakeColumnNames(num_columns);
  for (int row_index = 0; row_index < num_rows; row_index++) {
    DataStore::Row row;
    row.key = RowKeyString(row_index);
    for (int column_index = 0; column_index < num_columns; column_index++) {
      row.column_values[column_names[column_index]] =
          ValueString(row_index, column_index);
    }
    bigtable_store->WriteRow(DataStore::kObservations, std::move(row));
  }
}

// set limit_row = -1 to indicate an unbounded range.
void ReadRowsAndCheck(int num_columns, int start_row, bool inclusive,
                      int limit_row, int max_rows, int expected_num_rows,
                      bool expect_more_available) {
  std::unique_ptr<BigtableStore> bigtable_store(NewBigTableStore());
  std::vector<std::string> column_names = MakeColumnNames(num_columns);

  std::string limit_row_key;
  if (limit_row < 0) {
    limit_row_key = "";
  } else {
    limit_row_key = RowKeyString(limit_row);
  }
  DataStore::ReadResponse read_response = bigtable_store->ReadRows(
      DataStore::kObservations, RowKeyString(start_row), inclusive,
      limit_row_key, column_names, max_rows);

  EXPECT_EQ(kOK, read_response.status);
  EXPECT_EQ(expected_num_rows, read_response.rows.size());
  int row_index = (inclusive ? start_row : start_row + 1);
  for (const DataStore::Row& row : read_response.rows) {
    EXPECT_EQ(RowKeyString(row_index), row.key);
    EXPECT_EQ(num_columns, row.column_values.size());
    for (int column_index = 0; column_index < num_columns; column_index++) {
      EXPECT_EQ(ValueString(row_index, column_index),
                row.column_values.at(ColumnNameString(column_index)));
    }
    row_index++;
  }
  EXPECT_EQ(expect_more_available, read_response.more_available)
      << "start_row=" << start_row << " limit_row=" << limit_row
      << " max_rows=" << max_rows << " expected_num_rows=" << expected_num_rows
      << " row_index=" << row_index;
}

}  // namespace

TEST(BigtableStoreTest, WriteAndReadRows) {
  // Add 1000 rows of 3 columns each.
  AddRows(3, 1000);

  // Read rows [100, 175) with max_rows = 50. Expect 50 rows with more
  // available.
  ReadRowsAndCheck(3, 100, true, 175, 50, 50, true);

  // Read rows (100, 175) with max_rows = 50. Expect 50 rows with more
  // available.
  ReadRowsAndCheck(3, 100, false, 175, 50, 50, true);

  // Read rows [100, 175) with max_rows = 80. Expect 75 rows with no more
  // available.
  ReadRowsAndCheck(3, 100, true, 175, 80, 75, false);

  // Read rows (100, 175) with max_rows = 80. Expect 74 rows with no more
  // available.
  ReadRowsAndCheck(3, 100, false, 175, 80, 74, false);

  // Read rows [100, 175) with max_rows not specified. Expect 75 rows with no
  // more  available.
  ReadRowsAndCheck(3, 100, true, 175, 0, 75, false);

  // Read rows (100, 175) with max_rows not specified. Expect 74 rows with no
  // more  available.
  ReadRowsAndCheck(3, 100, false, 175, 0, 74, false);

  // Read rows [100, 300) with max_rows not specified. Expect 100 rows with
  // more  available.
  ReadRowsAndCheck(3, 100, true, 300, 0, 100, true);

  // Read rows (100, 300) with max_rows not specified. Expect 100 rows with
  // more  available.
  ReadRowsAndCheck(3, 100, false, 300, 0, 100, true);
}

// Tests reading an unbounded range.
TEST(BigtableStoreTest, UnboundedRange) {
  // Add 1000 rows of 3 columns each.
  AddRows(3, 1000);

  // Read rows [100, infinity) with max_rows = 50. Expect 50 rows with more
  // available.
  ReadRowsAndCheck(3, 100, true, -1, 50, 50, true);

  // Read rows (100, infinity) with max_rows = 50. Expect 50 rows with more
  // available.
  ReadRowsAndCheck(3, 100, false, -1, 50, 50, true);

  // Read rows [100, infinity) with max_rows not specified. Expect 100 rows with
  // more  available.
  ReadRowsAndCheck(3, 100, true, -1, 0, 100, true);

  // Read rows (100, infinity) with max_rows not specified. Expect 100 rows with
  // more  available.
  ReadRowsAndCheck(3, 100, false, -1, 0, 100, true);

  // Read rows [950, infinity) with max_rows not specified. Expect 50 rows with
  // no more  available.
  ReadRowsAndCheck(3, 950, true, -1, 0, 50, false);

  // Read rows (950, infinity) with max_rows not specified. Expect 49 rows with
  // no more  available.
  ReadRowsAndCheck(3, 950, false, -1, 0, 49, false);
}

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
