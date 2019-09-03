// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_FAKE_FILE_SYSTEM_H_
#define COBALT_SRC_LIB_UTIL_FAKE_FILE_SYSTEM_H_

#include <memory>
#include <string>
#include <vector>

#include "google/protobuf/io/zero_copy_stream.h"
#include "google/protobuf/io/zero_copy_stream_impl.h"
#include "src/lib/statusor/statusor.h"
#include "src/lib/util/file_system.h"
#include "src/lib/util/posix_file_system.h"

namespace cobalt::util {

// FileSystem is an abstract class used for interacting with the file system
// in a platform independent way.
class FakeFileSystem : public FileSystem {
 public:
  bool MakeDirectory(const std::string& /*directory*/) override { return false; }

  lib::statusor::StatusOr<std::vector<std::string>> ListFiles(
      const std::string& directory) override {
    if (fs_full_) {
      return real_.ListFiles(directory);
    }
    return Status::CANCELLED;
  }

  bool Delete(const std::string& file) override {
    if (fs_full_) {
      return real_.Delete(file);
    }
    return false;
  }

  lib::statusor::StatusOr<size_t> FileSize(const std::string& file) override {
    if (fs_full_) {
      return real_.FileSize(file);
    }
    return Status::CANCELLED;
  }

  bool FileExists(const std::string& file) override {
    if (fs_full_) {
      return real_.FileExists(file);
    }
    return false;
  }

  bool Rename(const std::string& from, const std::string& to) override {
    if (fs_full_) {
      return real_.Rename(from, to);
    }
    return false;
  }

  lib::statusor::StatusOr<ProtoInputStreamPtr> NewProtoInputStream(const std::string& file,
                                                                   int block_size) override {
    if (fs_full_) {
      return real_.NewProtoInputStream(file, block_size);
    }
    return Status::CANCELLED;
  }

  class NoWriteStreamBuf : public std::streambuf {
    std::streamsize xsputn(const char* /*s*/, std::streamsize /*n*/) override { throw ""; }
    int overflow(int /*c*/) override { throw ""; }
  };

  class NoWriteOutputStream : public ::google::protobuf::io::ZeroCopyOutputStream {
   public:
    explicit NoWriteOutputStream(int block_size)
        : ostream_(&buf_), stream_(&ostream_, block_size) {}

    bool Next(void** /*data*/, int* /*size*/) override { return false; }
    void BackUp(int /*count*/) override {}
    [[nodiscard]] int64_t ByteCount() const override { return 0; }

   private:
    NoWriteStreamBuf buf_;
    std::ostream ostream_;
    ::google::protobuf::io::OstreamOutputStream stream_;
  };

  lib::statusor::StatusOr<ProtoOutputStreamPtr> NewProtoOutputStream(const std::string& /*file*/,
                                                                     bool /* append */,
                                                                     int block_size) override {
    if (fs_full_) {
      return lib::statusor::StatusOr(std::make_unique<NoWriteOutputStream>(block_size));
    }
    return Status::CANCELLED;
  }

  void SimulateFullFs() { fs_full_ = true; }

 private:
  bool fs_full_ = false;
  PosixFileSystem real_;
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_FAKE_FILE_SYSTEM_H_
