// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_ATOMIC_PROTO_STORE_H_
#define COBALT_UTIL_ATOMIC_PROTO_STORE_H_

#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>

#include "third_party/tensorflow_statusor/status_macros.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace cobalt {
namespace util {

class AtomicProtoStore {
 public:
  AtomicProtoStore(std::string filename);

  // Write uses a series of operations to write new data. The goal of each of
  // these operations is that if the operation is interrupted or fails, the
  // store will still be valid.
  //
  // 1. Ensure a valid state of the files
  //    - Check if a file exists at NewFilename(). A file here indicates an
  //      interrupted Write operation, so it is cleaned up by attempting to
  //      delete the file at filename_, and rename NewFilename() to filename_.
  //      (This is equivalent performing steps 4/5 which were not completed
  //      after the previous write)
  //
  // 2. Write to a temporary file (TmpFilename())
  //    - Writing to a file is not atomic, but this temp file is guaranteed
  //      never to be read, so if the write is not finished, it is not an issue.
  //
  // 3. Rename the temp file to NewFilename()
  //    - Renames are as close to an atomic operation you can get in a
  //      filesystem. If the rename fails, nothing changes, but if it succeeds,
  //      then the store will immediately start reading from this file.
  //
  // 4. Delete original file (at filename_)
  //    - Since the Read operation has switched to using the file at
  //      NewFilename() for read operations, it is safe to delete the original
  //      file.
  //
  // 5. Rename the file at NewFilename() to filename_
  //    - Again, this is a rename so essentially atomic. If this succeeds, then
  //      Read operations should immediately switch to using this file. If it
  //      fails, the file should still exist at NewFilename() so the store
  //      should continue reading it successfully.
  //
  template <typename Proto>
  Status Write(const Proto &proto) {
    std::unique_lock<std::mutex> lock(mutex_);

    // Check if NewFilename() exists
    {
      std::string new_filename = NewFilename();
      std::ifstream ifs(new_filename);
      if (ifs) {
        // NewFilename() exists. We should clean up.
        ifs.close();
        DeleteOldData();  // Ignore errors since filename_ might not exist
        auto status = FinalizeNewFile(new_filename);
        if (!status.ok()) {
          // If finalizing NewFilename fails, we should bail since a write
          // operation is not safe.
          return Status(status.error_code(),
                        "Error during recovery: " + status.error_message(),
                        status.error_details());
        }
      }
    }

    auto tmp_filename = TmpFilename();

    std::ofstream tmpfile(tmp_filename);
    if (!tmpfile) {
      return Status(StatusCode::DATA_LOSS,
                    "Unable to open the temp file to write the proto `" +
                        tmp_filename + "`",
                    strerror(errno));
    }
    if (!proto.SerializeToOstream(&tmpfile)) {
      return Status(StatusCode::DATA_LOSS,
                    "Unable to serialize proto to the output stream.");
    }
    if (!tmpfile) {
      return Status(StatusCode::DATA_LOSS,
                    "Writing proto to temp file (" + tmp_filename + ") failed.",
                    strerror(errno));
    }

    std::string new_filename;
    CB_ASSIGN_OR_RETURN(new_filename, RenameTmpFile(tmp_filename));

    RETURN_IF_ERROR(DeleteOldData());
    RETURN_IF_ERROR(FinalizeNewFile(new_filename));

    return Status::OK;
  }

  template <typename Proto>
  Status Read(Proto *proto) {
    std::unique_lock<std::mutex> lock(mutex_);

    {
      std::ifstream new_ifstream(NewFilename());
      if (new_ifstream) {
        if (proto->ParseFromIfstream(&new_ifstream)) {
          return Status::OK;
        }
      }
    }

    std::ifstream input(filename_);
    if (!input) {
      return Status(StatusCode::NOT_FOUND,
                    "Unable to open the file at `" + filename_ + "`",
                    strerror(errno));
    }

    if (!proto->ParseFromIfstream(&input)) {
      return Status(
          StatusCode::INVALID_ARGUMENT,
          "Unable to parse the protobuf from the store. It is possible that "
          "the requested proto does not match the one in the store");
    }

    if (!input) {
      return Status(
          StatusCode::DATA_LOSS,
          "Reading from the file at `" + filename_ + "` caused an error.",
          strerror(errno));
    }

    return Status::OK;
  }

 private:
  tensorflow_statusor::StatusOr<std::string> WriteTmpFile(
      const std::string &data);
  tensorflow_statusor::StatusOr<std::string> RenameTmpFile(
      const std::string &tmp_filename);
  Status DeleteOldData();
  Status FinalizeNewFile(const std::string &new_filename);

  std::string TmpFilename();
  std::string NewFilename();

  std::mutex mutex_;
  const std::string filename_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_ATOMIC_PROTO_STORE_H_
