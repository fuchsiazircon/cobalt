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

}  // namespace

TEST(SWOOP, BORT) {
  EncryptionManager encryption_manager("", EncryptedMessage::NONE, "",
                                       EncryptedMessage::NONE);
  FileObservationStore store(&encryption_manager, kMaxBytesPerObservation,
                             kMaxBytesPerEnvelope, kMaxBytesTotal,
                             "/tmp/fos_test");

  Observation snorp;
  snorp.set_random_id("CHibbler");
  auto meta = std::make_unique<ObservationMetadata>();
  store.AddObservation(snorp, std::move(meta));
}

}  // namespace encoder
}  // namespace cobalt
