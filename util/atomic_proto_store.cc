// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <google/protobuf/io/zero_copy_stream_impl.h>

#include "third_party/tensorflow_statusor/status_macros.h"
#include "util/atomic_proto_store.h"

namespace cobalt {
namespace util {

using google::protobuf::MessageLite;
using std::string;
using tensorflow_statusor::StatusOr;

AtomicProtoStore::AtomicProtoStore(std::string filename)
    : filename_(filename){};

Status AtomicProtoStore::Write(const MessageLite &proto) {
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
  google::protobuf::io::OstreamOutputStream outstream(&tmpfile);
  if (!proto.SerializeToZeroCopyStream(&outstream)) {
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

Status AtomicProtoStore::Read(MessageLite *proto) {
  std::unique_lock<std::mutex> lock(mutex_);

  {
    std::ifstream new_ifstream(NewFilename());
    if (new_ifstream) {
      google::protobuf::io::IstreamInputStream istream(&new_ifstream);
      if (proto->ParseFromZeroCopyStream(&istream)) {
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

  google::protobuf::io::IstreamInputStream istream(&input);
  if (!proto->ParseFromZeroCopyStream(&istream)) {
    return Status(
        StatusCode::INVALID_ARGUMENT,
        "Unable to parse the protobuf from the store. Data is corrupt.");
  }

  if (!input.eof()) {
    return Status(StatusCode::DATA_LOSS,
                  "Reading from the file at `" + filename_ +
                      "` did not reach the end of the file.",
                  strerror(errno));
  }

  return Status::OK;
}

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
