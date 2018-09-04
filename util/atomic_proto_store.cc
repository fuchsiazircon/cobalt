// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/atomic_proto_store.h"
#include "third_party/tensorflow_statusor/status_macros.h"

namespace cobalt {
namespace util {

using std::string;
using tensorflow_statusor::StatusOr;

AtomicProtoStore::AtomicProtoStore(std::string filename)
    : filename_(filename){};

std::string AtomicProtoStore::TmpFilename() { return filename_ + ".tmp"; }
std::string AtomicProtoStore::NewFilename() { return filename_ + ".new"; }

StatusOr<string> AtomicProtoStore::RenameTmpFile(const string &tmp_filename) {
  auto new_filename = NewFilename();

  if (std::rename(tmp_filename.c_str(), new_filename.c_str()) != 0) {
    return Status(
        StatusCode::DATA_LOSS,
        "Unable to rename `" + tmp_filename + "` => `" + new_filename + "`.",
        strerror(errno));
  }

  return new_filename;
}

Status AtomicProtoStore::DeleteOldData() {
  {
    // If the OldData doesn't exist. We don't care.
    std::ifstream ifs(filename_);
    if (!ifs) {
      return Status::OK;
    }
  }
  if (std::remove(filename_.c_str()) != 0) {
    return Status(StatusCode::DATA_LOSS,
                  "Unable to remove old file `" + filename_ + "`.",
                  strerror(errno));
  }

  return Status::OK;
}

Status AtomicProtoStore::FinalizeNewFile(const std::string &new_filename) {
  if (std::rename(new_filename.c_str(), filename_.c_str()) != 0) {
    return Status(
        StatusCode::DATA_LOSS,
        "Unable to rename `" + new_filename + "` => `" + filename_ + "`.",
        strerror(errno));
  }

  return Status::OK;
}

}  // namespace util
}  // namespace cobalt
