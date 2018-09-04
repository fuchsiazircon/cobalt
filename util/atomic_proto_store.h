// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_ATOMIC_PROTO_STORE_H_
#define COBALT_UTIL_ATOMIC_PROTO_STORE_H_

#include <google/protobuf/message_lite.h>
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

// AtomicProtoStore is a durable method of storing a protobuf on disk.
//
// The store tries to guarantee that writes cannot corrupt the store. So long as
// a particular file is only being accessed by a single instance of
// AtomicProtoStore, writes should not be able to lose the data in the store.
class AtomicProtoStore {
 public:
  // Constructs an AtomicProtoStore
  //
  // |filename| the fully qualified path of the file to store data in.
  explicit AtomicProtoStore(std::string filename);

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
  Status Write(const google::protobuf::MessageLite &proto);

  Status Read(google::protobuf::MessageLite *proto);

 protected:
  virtual tensorflow_statusor::StatusOr<std::string> RenameTmpFile(
      const std::string &tmp_filename);
  virtual Status DeleteOldData();
  virtual Status FinalizeNewFile(const std::string &new_filename);

  std::string TmpFilename();
  std::string NewFilename();

  std::mutex mutex_;
  const std::string filename_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_ATOMIC_PROTO_STORE_H_
