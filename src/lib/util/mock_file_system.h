// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_
#define COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_

#include <string>
#include <vector>

#include "gmock/gmock.h"
#include "src/lib/util/file_system.h"
#include "third_party/statusor/statusor.h"

namespace cobalt::util {

// FileSystem is an abstract class used for interacting with the file system
// in a platform independent way.
class MockFileSystem : public FileSystem {
 public:
  MOCK_METHOD(bool, MakeDirectory, (const std::string &directory), (override));
  MOCK_METHOD(statusor::StatusOr<std::vector<std::string>>, ListFiles,
              (const std::string &directory), (override));
  MOCK_METHOD(bool, Delete, (const std::string &file), (override));
  MOCK_METHOD(statusor::StatusOr<size_t>, FileSize, (const std::string &file), (override));
  MOCK_METHOD(bool, FileExists, (const std::string &file), (override));
  MOCK_METHOD(bool, Rename, (const std::string &from, const std::string &to), (override));
  MOCK_METHOD(std::unique_ptr<FileSystem::StreamBuf>, Open, (const std::string &file), (override));
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_
