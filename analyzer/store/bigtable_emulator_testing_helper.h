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

#ifndef COBALT_ANALYZER_STORE_BIGTABLE_EMULATOR_TESTING_HELPER_H_
#define COBALT_ANALYZER_STORE_BIGTABLE_EMULATOR_TESTING_HELPER_H_

#include "analyzer/store/bigtable_admin.h"
#include "analyzer/store/bigtable_store.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

// This file contains utilities useful to our Bigtable Emulator tests. These
// are tests that assume the existence of a local Bigtable Emulator process
// and connect to it via gRPC.

namespace cobalt {
namespace analyzer {
namespace store {

// A concrete instantiation of the parameter DataStoreFactory used in several
// of our templated tests. The NewStore() function returns a BigtableStore*
// that will connect to the local Bigtable Emulator listening one the
// default port.
class BigtableStoreEmulatorFactory {
 public:
  static BigtableStore* NewStore() {
    static const char* kTestProject = "TestProject";
    static const char* kTestInstance = "TestInstance";

    // This is the default URL for the Bigtable Emulator. Currently that is
    // always used in our emulator-based tests.
    static const char* kDefaultUrl = "localhost:9000";

    BigtableAdmin bigtable_admin(kDefaultUrl,
                                 grpc::InsecureChannelCredentials(),
                                 kTestProject, kTestInstance);

    // Besides ensuring that the Cobalt tables have been created in the
    // Bigtable Emulator, this also has the side effect of ensuring that
    // the Bigtable Emulator is up and listening.
    EXPECT_TRUE(bigtable_admin.CreateTablesIfNecessary());

    return new BigtableStore(kDefaultUrl, grpc::InsecureChannelCredentials(),
                             kTestProject, kTestInstance);
  }
};

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_STORE_BIGTABLE_EMULATOR_TESTING_HELPER_H_
