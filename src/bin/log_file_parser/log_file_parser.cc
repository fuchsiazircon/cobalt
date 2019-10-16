// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>

#include "gflags/gflags.h"
#include "google/protobuf/io/zero_copy_stream_impl.h"
#include "google/protobuf/message_lite.h"
#include "src/lib/util/log_file.h"
#include "src/lib/util/posix_file_system.h"
#include "src/logging.h"
#include "src/pb/clearcut_extensions.pb.h"
#include "src/pb/envelope.pb.h"
#include "src/pb/observation.pb.h"
#include "src/pb/observation2.pb.h"
#include "src/pb/observation_batch.pb.h"

DEFINE_string(log_file, "", "Path to a file containing multiple serialized Cobalt log messages.");

int main(int argc, char* argv[]) {
  google::ParseCommandLineFlags(&argc, &argv, true);
  INIT_LOGGING(argv[0]);

  CHECK(!FLAGS_log_file.empty());

  cobalt::util::PosixFileSystem fs;
  {
    auto ifs = fs.NewProtoInputStream(FLAGS_log_file);
    CHECK_EQ(cobalt::util::StatusCode::OK, ifs.status().error_code());
    cobalt::Envelope envelope;
    while (cobalt::util::ReadDelimitedFrom(ifs.ValueOrDie().get(), &envelope)) {
      VLOG(4) << "Read an envelope with batch size: " << envelope.batch_size();
      for (const auto& batch : envelope.batch()) {
        VLOG(4) << "  Encrypted observations: " << batch.encrypted_observation_size();
        for (const auto& encrypted_message : batch.encrypted_observation()) {
          if (encrypted_message.scheme() != cobalt::EncryptedMessage::NONE) {
            VLOG(4) << "    Ignoring encrypted observations of length: "
                    << encrypted_message.ciphertext().size();
            continue;
          }
          cobalt::Observation2 observation;
          if (!observation.ParseFromString(encrypted_message.ciphertext())) {
            VLOG(4) << "    Ignoring unparseable observations of length: "
                    << encrypted_message.ciphertext().size();
            continue;
          }
          VLOG(4) << "    Successfully parsed observation for: " << batch.meta_data().customer_id()
                  << ", " << batch.meta_data().project_id() << ", " << batch.meta_data().metric_id()
                  << ", " << batch.meta_data().report_id();
        }
      }
    }
  }

  exit(0);
}
