// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_OBSERVATION_UPLOADER_H_
#define COBALT_ENCODER_OBSERVATION_UPLOADER_H_

#include <string>

#include "./encrypted_message.pb.h"
#include "encoder/observation_store.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace encoder {

class ObservationUploader {
 public:
  ObservationUploader(const std::string& analyzer_public_key_pem,
                      EncryptedMessage::EncryptionScheme analyzer_scheme,
                      const std::string& shuffler_public_key_pem,
                      EncryptedMessage::EncryptionScheme shuffler_scheme,
                      std::unique_ptr<ObservationStore> observation_store);

  virtual ~ObservationUploader();

  enum AddStatus {
    // AddObservation() succeeded.
    kOk = 0,

    // The Observation was not added to the Envelope because it is
    // too big.
    kObservationTooBig,

    // The Observation was not added to the Envelope because the
    // envelope is full. The Observation itself is not too big
    // to be added otherwise.
    kStoreFull,

    // The Observation was not added to the Envelope because the encryption
    // failed.
    kEncryptionFailed,
  };

  AddStatus AddObservation(const Observation& observation,
                           std::unique_ptr<ObservationMetadata> metadata);

  // Start the worker thread for the uploader if there is one.
  void StartWorkerThread();

  using SendCallback = std::function<void(bool)>;

  // Requests that the uploader upload observations soon.
  virtual void RequestSendSoon(SendCallback send_callback = SendCallback()) {
    send_callback(true);
  };

  // Waits until the worker thread is idle if there is one.
  virtual void WaitUntilIdle(std::chrono::seconds max_wait){};

 protected:
  bool EncryptToAnalyzer(const Observation& observation,
                         EncryptedMessage* encrypted_message);
  bool EncryptToShuffler(const Observation& observation,
                         EncryptedMessage* encrypted_message);

 private:
  // The worker thread.
  virtual void DoWork(){};
  // Do what is required to tell the worker thread to shut down.
  virtual void ShutDown(){};

  util::EncryptedMessageMaker encrypt_to_analyzer_;
  util::EncryptedMessageMaker encrypt_to_shuffler_;
  std::unique_ptr<ObservationStore> observation_store_;
  std::thread worker_thread_;
};

class DispatchedObservationUploader : public ObservationUploader {
  DispatchedObservationUploader(
      const std::string& analyzer_public_key_pem,
      EncryptedMessage::EncryptionScheme analyzer_scheme,
      const std::string& shuffler_public_key_pem,
      EncryptedMessage::EncryptionScheme shuffler_scheme,
      std::unique_ptr<ObservationStore> observation_store);

  void RequestSendSoon(std::function<void(bool)> send_callback);
  void WaitUntilIdle(std::chrono::seconds max_wait);
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_OBSERVATION_UPLOADER_H_
