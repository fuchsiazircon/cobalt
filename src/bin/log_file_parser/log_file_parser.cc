// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "src/lib/util/encrypted_message_util.h"
#include "src/lib/util/protected_fields.h"
#include "src/logging.h"

#include "gflags/gflags.h"
#include "src/bin/test_app/test_app.h"
#include "src/logging.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <fstream>
#include <utility>

#include "google/protobuf/io/zero_copy_stream_impl.h"
#include "google/protobuf/message.h"
#include "google/protobuf/text_format.h"

DEFINE_string(log_file, "",
              "Path to a file containing multiple serialized Cobalt log messages.");

// From https://stackoverflow.com/a/22927149
bool ReadDelimitedFrom(
    google::protobuf::io::ZeroCopyInputStream* rawInput,
    google::protobuf::MessageLite* message) {
  // We create a new coded stream for each message.  Don't worry, this is fast,
  // and it makes sure the 64MB total size limit is imposed per-message rather
  // than on the whole stream.  (See the CodedInputStream interface for more
  // info on this limit.)
  google::protobuf::io::CodedInputStream input(rawInput);

  // Read the size.
  uint32_t size;
  if (!input.ReadVarint32(&size)) return false;

  // Tell the stream not to read beyond that size.
  google::protobuf::io::CodedInputStream::Limit limit =
      input.PushLimit(size);

  // Parse the message.
  if (!message->MergeFromCodedStream(&input)) return false;
  if (!input.ConsumedEntireMessage()) return false;

  // Release the limit.
  input.PopLimit(limit);

  return true;
}

int main(int argc, char* argv[]) {
  google::SetUsageMessage(
      "Cobalt test client application.\n"
      "There are three modes of operation controlled by the -mode flag:\n"
      "interactive: The program runs an interactive command-loop.\n"
      "send-once: The program sends a single Envelope described by the flags.\n"
      "automatic: The program runs forever sending many Envelopes with "
      "randomly generated values.");
  google::ParseCommandLineFlags(&argc, &argv, true);
  INIT_LOGGING(argv[0]);

  CHECK(!FLAGS_log_file.empty());

  int fd = open(FLAGS_log_file.c_str(), O_RDONLY);
  {
    google::protobuf::io::FileInputStream file_input_stream(fd);
    cobalt::Envelope envelope;
    while (ReadDelimitedFrom(&file_input_stream, &envelope)) {
      VLOG(2) << "Read an envelope with batch size: " << envelope.batch_size();
    }
  }
  close(fd);

  exit(0);
}
