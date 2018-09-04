// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_CONSISTENT_PROTO_STORE_H_
#define COBALT_UTIL_CONSISTENT_PROTO_STORE_H_

#include <google/protobuf/message_lite.h>
#include <memory>
#include <mutex>
#include <string>

#include "third_party/tensorflow_statusor/status_macros.h"
#include "third_party/tensorflow_statusor/statusor.h"
#include "util/file_system.h"
#include "util/status.h"

namespace cobalt {
namespace util {

// ConsistentProtoStore is a persistent store of a single protocol buffer
// message that guarantees consistent updates.
class ConsistentProtoStore {
 public:
  // Constructs an ConsistentProtoStore
  //
  // |filename| the fully qualified path of the file to store data in.
  explicit ConsistentProtoStore(std::string filename,
                                std::unique_ptr<FileSystem> fs);

  // Writes |proto| to the store, overwriting any previously written proto.
  // Consistency is guaranteed in that if the operation fails, the previously
  // written proto will not have been corrupted and may be read via the Read()
  // method.
  Status Write(const google::protobuf::MessageLite &proto);

  // Reads the previously written proto into |proto|.
  //
  // A failure either means that no proto has ever been written, or that the
  // data is corrupt (does not represent a valid protocol buffer).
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
  std::unique_ptr<FileSystem> fs_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_CONSISTENT_PROTO_STORE_H_
