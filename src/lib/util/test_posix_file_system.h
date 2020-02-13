// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_TEST_POSIX_FILE_SYSTEM_H_
#define COBALT_SRC_LIB_UTIL_TEST_POSIX_FILE_SYSTEM_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "src/lib/util/posix_file_system.h"

namespace cobalt::util {

// PosixFileSystem implements FileSystem for posix compliant systems.
class TestPosixFileSystem : public PosixFileSystem {
 public:
  // bool MakeDirectory(const std::string &directory) override;
  // lib::statusor::StatusOr<std::vector<std::string>> ListFiles(
  // const std::string &directory) override;
  // bool Delete(const std::string &file) override;
  // lib::statusor::StatusOr<size_t> FileSize(const std::string &file) override;
  // bool FileExists(const std::string &file) override;
  // bool Rename(const std::string &from, const std::string &to) override;

  using FileSystem::NewProtoInputStream;
  lib::statusor::StatusOr<ProtoInputStreamPtr> NewProtoInputStream(const std::string &file,
                                                                   int block_size) override {
    files_read_[file] += 1;
    return PosixFileSystem::NewProtoInputStream(file, block_size);
  }

  using FileSystem::NewProtoOutputStream;
  lib::statusor::StatusOr<ProtoOutputStreamPtr> NewProtoOutputStream(const std::string &file,
                                                                     bool append,
                                                                     int block_size) override {
    files_written_[file] += 1;
    return PosixFileSystem::NewProtoOutputStream(file, append, block_size);
  }

  uint32_t TimesWritten(const std::string &file) {
    if (files_written_.find(file) == files_written_.end()) {
      return 0;
    }

    return files_written_[file];
  }

  uint32_t TimesRead(const std::string &file) {
    if (files_read_.find(file) == files_read_.end()) {
      return 0;
    }

    return files_read_[file];
  }

 private:
  std::map<std::string, uint32_t> files_read_;
  std::map<std::string, uint32_t> files_written_;
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_TEST_POSIX_FILE_SYSTEM_H_
