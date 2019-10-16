// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/log_file.h"

#include "google/protobuf/io/coded_stream.h"
#include "src/logging.h"

namespace cobalt::util {

bool WriteDelimitedTo(const google::protobuf::MessageLite& message,
                      google::protobuf::io::ZeroCopyOutputStream* rawOutput) {
  google::protobuf::io::CodedOutputStream output(rawOutput);

  // Write the size so readers know where to delimit the serialized messages.
  const int size = message.ByteSize();
  output.WriteVarint32(size);

  // Write the serialized protocol buffer message.
  uint8_t* buffer = output.GetDirectBufferForNBytesAndAdvance(size);
  if (buffer != nullptr) {
    // Optimization: The message fits in one buffer, so use the faster direct-to-array
    // serialization path.
    message.SerializeWithCachedSizesToArray(buffer);
  } else {
    // Slightly-slower path when the message is multiple buffers.
    message.SerializeWithCachedSizes(&output);
    if (output.HadError()) {
      LOG(ERROR) << "Failed to write the output message";
      return false;
    }
  }

  return true;
}

bool ReadDelimitedFrom(google::protobuf::io::ZeroCopyInputStream* rawInput,
                       google::protobuf::MessageLite* message) {
  google::protobuf::io::CodedInputStream input(rawInput);

  // Read the size.
  uint32_t size;
  if (!input.ReadVarint32(&size)) {
    LOG(INFO) << "Failed to parse the message size, usually this means the input is now empty.";
    return false;
  }

  // Tell the stream not to read beyond that size.
  google::protobuf::io::CodedInputStream::Limit limit = input.PushLimit(size);

  // Parse the message.
  if (!message->ParseFromCodedStream(&input)) {
    LOG(ERROR) << "Failed to parse the proto type from the input";
    return false;
  }
  if (!input.ConsumedEntireMessage()) {
    LOG(ERROR) << "Input data was not fully consumed when reading message";
    return false;
  }

  // Release the limit.
  input.PopLimit(limit);
  return true;
}

}  // namespace cobalt::util
