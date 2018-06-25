// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <utility>

#include "encoder/file_observation_store.h"

#include "./gtest.h"

namespace cobalt {
namespace encoder {

namespace {

const size_t kMaxBytesPerObservation = 50;
const size_t kMaxBytesPerEnvelope = 200;
const size_t kMaxBytesTotal = 1000;
// Note(rudominer) Because kMinEnvelopeSendSize = 170 and
// kMaxBytesPerEnvelope = 200, and our tests use Observations of size
// 40 bytes, the worker thread will attempt to send Envelopes that contain
// exactly 5, 40-byte Observations. (4 * 40 < 170 and 6 * 40 > 200 ).
const size_t kMinEnvelopeSendSize = 170;

}  // namespace

TEST(SWOOP, BORT) {
  EncryptionManager encryption_manager("", EncryptedMessage::NONE, "",
                                       EncryptedMessage::NONE);
  FileObservationStore store(&encryption_manager, kMaxBytesPerObservation,
                             kMaxBytesPerEnvelope, kMaxBytesTotal,
                             kMinEnvelopeSendSize, "/tmp/fos_test");

  Observation snorp;
  snorp.set_random_id("CHibbler");
  auto meta = std::make_unique<ObservationMetadata>();
  store.AddObservation(snorp, std::move(meta));
}

}  // namespace encoder
}  // namespace cobalt
