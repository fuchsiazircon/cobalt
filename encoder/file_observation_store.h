// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_FILE_OBSERVATION_STORE_H_
#define COBALT_ENCODER_FILE_OBSERVATION_STORE_H_

#include <deque>
#include <fstream>
#include <memory>
#include <string>

#include "encoder/encryption_manager.h"
#include "encoder/envelope_maker.h"
#include "encoder/observation_store.h"

namespace cobalt {
namespace encoder {

// FileObservationStore uses the file system to persist observations to disk so
// we don't lose observations in case of power failure or crashes.
class FileObservationStore : public ObservationStore {
 public:
  FileObservationStore(EncryptionManager *encryption_manager,
                       size_t max_bytes_per_observation,
                       size_t max_bytes_per_envelope, size_t max_bytes_total,
                       size_t min_bytes_per_envelope,
                       const std::string &root_directory);

  StoreStatus StoreMessageAndMetadata(
      std::unique_ptr<EncryptedMessage> message,
      std::unique_ptr<ObservationMetadata> metadata) override;
  std::unique_ptr<EnvelopeContainer> GetEnvelopeContainer() override;
  void ReturnEnvelopes(
      std::deque<std::unique_ptr<EnvelopeContainer>> envelopes) override;
  size_t Size() const override;
  size_t NewestEnvelopeSize() const override;
  bool Empty() const override;

 private:
  std::string InProgressName() {
    return root_directory_ + "/in_progress.textproto";
  }
  std::string FinalizedName();
  std::ofstream *GetCurrentFile();
  void CloseCurrentFile() { current_file_ = nullptr; }

  std::string root_directory_;

  mutable std::mutex write_mutex_;
  std::string last_written_metadata_;
  std::unique_ptr<std::ofstream> current_file_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_FILE_OBSERVATION_STORE_H_
