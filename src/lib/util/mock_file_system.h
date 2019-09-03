// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_
#define COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_

#include <memory>
#include <string>
#include <vector>

#include "gmock/gmock.h"
#include "src/lib/util/file_system.h"
#include "src/lib/util/posix_file_system.h"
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
  MOCK_METHOD(std::unique_ptr<FileSystem::InputStream>, Istream, (const std::string &file),
              (override));
  MOCK_METHOD(std::unique_ptr<FileSystem::OutputStream>, Ostream, (const std::string &file),
              (override));

  void DelegateToReal() {
    ON_CALL(*this, MakeDirectory).WillByDefault([this](const std::string &directory) {
      return real_.MakeDirectory(directory);
    });

    ON_CALL(*this, ListFiles).WillByDefault([this](const std::string &directory) {
      return real_.ListFiles(directory);
    });

    ON_CALL(*this, Delete).WillByDefault([this](const std::string &file) {
      return real_.Delete(file);
    });

    ON_CALL(*this, FileSize).WillByDefault([this](const std::string &file) {
      return real_.FileSize(file);
    });

    ON_CALL(*this, FileExists).WillByDefault([this](const std::string &file) {
      return real_.FileExists(file);
    });

    ON_CALL(*this, Rename).WillByDefault([this](const std::string &from, const std::string &to) {
      return real_.Rename(from, to);
    });

    ON_CALL(*this, Istream).WillByDefault([this](const std::string &file) {
      return real_.Istream(file);
    });

    ON_CALL(*this, Ostream).WillByDefault([this](const std::string &file) {
      return real_.Ostream(file);
    });
  }

 private:
  PosixFileSystem real_;
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_MOCK_FILE_SYSTEM_H_
