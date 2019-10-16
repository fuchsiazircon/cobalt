// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Utility methods for writing Cobalt's proto log messages.
//
// WriteDelimitedTo will write multiple protocol buffer messages to an output stream (usually a
// file). The format of the written messages is suitable for reading with ReadDelimitedFrom. These
// are useful on systems where there are no other choices for writing protocol buffers to files
// (such as mobile clients).

#ifndef COBALT_SRC_LIB_UTIL_LOG_FILE_H_
#define COBALT_SRC_LIB_UTIL_LOG_FILE_H_

#include "google/protobuf/io/zero_copy_stream_impl.h"
#include "google/protobuf/message_lite.h"

namespace cobalt::util {

// Serialize a protocol buffer to an output stream, delimited by its length.
//
// Returns true if the message was successfully serialized and written, false if an error occurred.
bool WriteDelimitedTo(const google::protobuf::MessageLite& message,
                      google::protobuf::io::ZeroCopyOutputStream* rawOutput);

// Read one instance of a protocol buffer message from an input stream.
//
// Assumes the same length delimiting as is used when writing by WriteDelimitedTo.
// Returns true if the reading succeeded, and false if there is nothing left to read or an error
// occurs.
bool ReadDelimitedFrom(google::protobuf::io::ZeroCopyInputStream* rawInput,
                       google::protobuf::MessageLite* message);

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_LOG_FILE_H_
