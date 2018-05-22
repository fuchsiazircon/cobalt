// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <thread>

#include "./logging.h"
#include "encoder/observation_uploader.h"

namespace cobalt {
namespace encoder {

ObservationUploader::ObservationUploader(
    const std::string& analyzer_public_key_pem,
    EncryptedMessage::EncryptionScheme analyzer_scheme,
    const std::string& shuffler_public_key_pem,
    EncryptedMessage::EncryptionScheme shuffler_scheme,
    std::unique_ptr<ObservationStore> observation_store)
    : encrypt_to_analyzer_(analyzer_public_key_pem, analyzer_scheme),
      encrypt_to_shuffler_(shuffler_public_key_pem, shuffler_scheme),
      observation_store_(std::move(observation_store)) {}

ObservationUploader::~ObservationUploader() {
  if (!worker_thread_.joinable()) {
    return;
  }
  ShutDown();
  VLOG(4) << "ObservationUploader waiting for worker thread to exit...";
  worker_thread_.join();
}

ObservationUploader::AddStatus ObservationUploader::AddObservation(
    const Observation& observation,
    std::unique_ptr<ObservationMetadata> metadata) {
  EncryptedMessage encrypted_message;
  if (!EncryptToAnalyzer(observation, &encrypted_message)) {
    VLOG(1) << "ERROR: Encryption of Observations failed! Observation not "
               "added to batch.";
    return kEncryptionFailed;
  }

  switch (observation_store_->StoreMessageAndMetadata(encrypted_message,
                                                      std::move(metadata))) {
    case ObservationStore::kOk:
      return kOk;
    case ObservationStore::kObservationTooBig:
      return kObservationTooBig;
    case ObservationStore::kStoreFull:
      return kStoreFull;
  }
}

bool ObservationUploader::EncryptToAnalyzer(
    const Observation& observation, EncryptedMessage* encrypted_message) {
  return encrypt_to_analyzer_.Encrypt(observation, encrypted_message);
}

bool ObservationUploader::EncryptToShuffler(
    const Observation& observation, EncryptedMessage* encrypted_message) {
  return encrypt_to_shuffler_.Encrypt(observation, encrypted_message);
}

void ObservationUploader::StartWorkerThread() {
  std::thread t([this] { this->DoWork(); });
  worker_thread_ = std::move(t);
}

DispatchedObservationUploader::DispatchedObservationUploader(
    const std::string& analyzer_public_key_pem,
    EncryptedMessage::EncryptionScheme analyzer_scheme,
    const std::string& shuffler_public_key_pem,
    EncryptedMessage::EncryptionScheme shuffler_scheme,
    std::unique_ptr<ObservationStore> observation_store)
    : ObservationUploader(analyzer_public_key_pem, analyzer_scheme,
                          shuffler_public_key_pem, shuffler_scheme,
                          std::move(observation_store)) {}

void DispatchedObservationUploader::RequestSendSoon(
    std::function<void(bool)> send_callback) {}

void DispatchedObservationUploader::WaitUntilIdle(
    std::chrono::seconds max_wait) {}

}  // namespace encoder
}  // namespace cobalt
