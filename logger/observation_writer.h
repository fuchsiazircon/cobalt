// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "./observation2.pb.h"
#include "encoder/observation_store.h"
#include "encoder/observation_store_update_recipient.h"
#include "util/encrypted_message_util.h"
#include "logger/status.h"

namespace cobalt {
namespace logger {

class ObservationWriterInterface {
 public:
  virtual ~ObservationWriterInterface() = default;

  virtual Status WriteObservation(const Observation2& observation,
                                  std::unique_ptr<ObservationMetadata> metadata) = 0;
};


class ObservationWriter : ObservationWriterInterface {
  public:
  ObservationWriter(std::unique_ptr<encoder::ObservationStoreWriterInterface> observation_store,
                    std::unique_ptr<encoder::ObservationStoreUpdateRecipient> update_recipient,
                    std::unique_ptr<util::EncryptedMessageMaker> observation_encrypter) :
      observation_store_(std::move(observation_store)),
      update_recipient_(std::move(update_recipient)),
       observation_encrypter_(std::move(observation_encrypter)) {};

  virtual ~ObservationWriter() = default;

  Status WriteObservation(const Observation2& observation,
                          std::unique_ptr<ObservationMetadata> metadata) override;

 private:
   std::unique_ptr<encoder::ObservationStoreWriterInterface> observation_store_;
   std::unique_ptr<encoder::ObservationStoreUpdateRecipient> update_recipient_;
   std::unique_ptr<util::EncryptedMessageMaker> observation_encrypter_;
};

} // logger
} // cobalt
