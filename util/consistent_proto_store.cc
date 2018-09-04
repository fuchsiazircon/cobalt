// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "util/consistent_proto_store.h"

#include <google/protobuf/io/zero_copy_stream_impl.h>

#include <fstream>
#include <iostream>
#include <utility>

#include "third_party/tensorflow_statusor/status_macros.h"

namespace cobalt {
namespace util {

using google::protobuf::MessageLite;
using std::string;
using tensorflow_statusor::StatusOr;

ConsistentProtoStore::ConsistentProtoStore(std::string filename,
                                           std::unique_ptr<FileSystem> fs)
    : filename_(filename), fs_(std::move(fs)) {}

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
Status ConsistentProtoStore::Write(const MessageLite &proto) {
  std::unique_lock<std::mutex> lock(mutex_);

  // Check if NewFilename() exists
  {
    std::string new_filename = NewFilename();
    if (fs_->FileExists(new_filename)) {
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

Status ConsistentProtoStore::Read(MessageLite *proto) {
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

std::string ConsistentProtoStore::TmpFilename() { return filename_ + ".tmp"; }
std::string ConsistentProtoStore::NewFilename() { return filename_ + ".new"; }

StatusOr<string> ConsistentProtoStore::RenameTmpFile(
    const string &tmp_filename) {
  auto new_filename = NewFilename();

  if (!fs_->Rename(tmp_filename, new_filename)) {
    return Status(
        StatusCode::DATA_LOSS,
        "Unable to rename `" + tmp_filename + "` => `" + new_filename + "`.",
        strerror(errno));
  }

  return new_filename;
}

Status ConsistentProtoStore::DeleteOldData() {
  {
    // If the OldData doesn't exist. We don't care.
    std::ifstream ifs(filename_);
    if (!ifs) {
      return Status::OK;
    }
  }
  if (!fs_->Delete(filename_)) {
    return Status(StatusCode::DATA_LOSS,
                  "Unable to remove old file `" + filename_ + "`.",
                  strerror(errno));
  }

  return Status::OK;
}

Status ConsistentProtoStore::FinalizeNewFile(const std::string &new_filename) {
  if (!fs_->Rename(new_filename, filename_)) {
    return Status(
        StatusCode::DATA_LOSS,
        "Unable to rename `" + new_filename + "` => `" + filename_ + "`.",
        strerror(errno));
  }

  return Status::OK;
}

}  // namespace util
}  // namespace cobalt
