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

#include "analyzer/store/data_store_test.h"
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

}  // namespace

class BigtableStoreEmulatorFactory {
 public:
  static BigtableStore* NewStore() {
    EXPECT_EQ(0, InitSchema());
    return new BigtableStore(
        kTableName, grpc::CreateChannel(kBtEmulatorUrl,
                                        grpc::InsecureChannelCredentials()));
  }
};

INSTANTIATE_TYPED_TEST_CASE_P(BigtableStoreEmulatorTest, DataStoreTest,
                              BigtableStoreEmulatorFactory);

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt
