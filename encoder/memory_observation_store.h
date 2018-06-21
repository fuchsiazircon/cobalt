// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_
#define COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_

#include "encoder/envelope_maker.h"
#include "encoder/observation_store.h"

namespace cobalt {
namespace encoder {

class MemoryObservationStore : public ObservationStore {
 public:
  // Parameters passed to the MemoryObservationStore constructor that will be
  // used to construct EnvelopeMakers. See the documentation of the
  // EnvelopeMaker constructor.
  class EnvelopeMakerParams {
   public:
    EnvelopeMakerParams(std::string analyzer_public_key_pem,
                        EncryptedMessage::EncryptionScheme analyzer_scheme,
                        std::string shuffler_public_key_pem,
                        EncryptedMessage::EncryptionScheme shuffler_scheme)
        : analyzer_public_key_pem_(analyzer_public_key_pem),
          analyzer_scheme_(analyzer_scheme),
          shuffler_public_key_pem_(shuffler_public_key_pem),
          shuffler_scheme_(shuffler_scheme) {}

   private:
    friend class MemoryObservationStore;
    std::string analyzer_public_key_pem_;
    EncryptedMessage::EncryptionScheme analyzer_scheme_;
    std::string shuffler_public_key_pem_;
    EncryptedMessage::EncryptionScheme shuffler_scheme_;
  };

  MemoryObservationStore(EnvelopeMakerParams envelope_maker_params);

  StoreStatus StoreMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) override;
  std::unique_ptr<EnvelopeRef> GetEnvelope() override;
  size_t Size() const override;
  bool Empty() const override;

 private:
  const EnvelopeMakerParams envelope_maker_params_;

  mutable std::mutex envelope_mutex_;
  std::unique_ptr<EnvelopeMaker> current_envelope_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_MEMORY_OBSERVATION_STORE_H_
