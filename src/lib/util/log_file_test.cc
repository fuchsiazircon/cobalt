// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/log_file.h"

#include "src/pb/envelope.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"

namespace cobalt::util {

TEST(LogFile, EmptyFile) {
  cobalt::Envelope envelope;

  std::string stream;
  { google::protobuf::io::StringOutputStream ofs(&stream); }

  google::protobuf::io::ArrayInputStream ifs(stream.data(), stream.size());
  int envelope_count = 0;
  while (cobalt::util::ReadDelimitedFrom(&ifs, &envelope)) {
    envelope_count++;
  }
  EXPECT_EQ(0, envelope_count);
}

TEST(LogFile, OneRecord) {
  cobalt::Envelope envelope;
  envelope.set_api_key("test-key");

  std::string stream;
  {
    google::protobuf::io::StringOutputStream ofs(&stream);
    cobalt::util::WriteDelimitedTo(envelope, &ofs);
  }

  google::protobuf::io::ArrayInputStream ifs(stream.data(), stream.size());
  int envelope_count = 0;
  while (cobalt::util::ReadDelimitedFrom(&ifs, &envelope)) {
    EXPECT_EQ("test-key", envelope.api_key());
    envelope_count++;
  }
  EXPECT_EQ(1, envelope_count);
}

TEST(LogFile, MultipleRecords) {
  std::string stream;
  {
    google::protobuf::io::StringOutputStream ofs(&stream);
    for (int i = 0; i < 3; i++) {
      cobalt::Envelope envelope;
      envelope.set_api_key(std::to_string(i));
      cobalt::util::WriteDelimitedTo(envelope, &ofs);
    }
  }

  google::protobuf::io::ArrayInputStream ifs(stream.data(), stream.size());

  cobalt::Envelope envelope;
  int envelope_count = 0;
  while (cobalt::util::ReadDelimitedFrom(&ifs, &envelope)) {
    EXPECT_EQ(std::to_string(envelope_count), envelope.api_key());
    envelope_count++;
  }
  EXPECT_EQ(3, envelope_count);
}

}  // namespace cobalt::util
