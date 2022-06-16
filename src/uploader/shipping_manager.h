// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_UPLOADER_SHIPPING_MANAGER_H_
#define COBALT_SRC_UPLOADER_SHIPPING_MANAGER_H_

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "src/lib/clearcut/uploader.h"
#include "src/lib/util/encrypted_message_util.h"
#include "src/lib/util/file_system.h"
#include "src/lib/util/protected_fields.h"
#include "src/logger/internal_metrics.h"
#include "src/logging.h"
#include "src/pb/envelope.pb.h"
#include "src/public/diagnostics_interface.h"
#include "src/system_data/configuration_data.h"

namespace cobalt::uploader {

// ShippingManager is the client-side component of Cobalt responsible for
// periodically sending Envelopes, encrypted to the Shuffler, from the device
// to the server. In Cobalt, Observations are accumulated in the Observation
// Store. The ShippingManager maintains a background thread that periodically
// reads Envelopes from the Observation Store, encrypts the Envelopes, and
// sends them to Cobalt's backend server. ShippingManager also performs
// expedited off-schedule sends when too much unsent Observation data has
// accumulated. A client may also explicitly request an expedited send.
//
// ShippingManager is an abstract class. Most of the logic is contained in
// ShippingManager itself but a subclass must be defined for each type of
// backend server to which we need to ship. This allows us to switch to
// a different type of backend server without changing this class.
//
// Usage: Construct an instance of a concrete subclass of ShippingManager,
// invoke Start() once. Whenever an observation is added to the
// ObservationStore, call NotifyObservationsAdded() which allows ShippingManager
// to check if it needs to send early. Optionally invoke RequestSendSoon() to
// expedite a send operation.
//
// Usually a single ShippingManager will be constructed for a device.
class ShippingManager {
 public:
  // Constructor
  ShippingManager();

  virtual ~ShippingManager() = default;

  // Resets the internal metrics for the ShippingManager and the ClearcutUploader to use the
  // provided logger.
  virtual void ResetInternalMetrics(logger::InternalMetrics* internal_metrics) = 0;

  enum Impl {
    OTHER = 0,

    // This is an instance of the ClearcutV1ShippingManager
    CLEARCUTV1 = 1
  };

  // Returns some information about which implementation of ShippingManager
  // this is an instance of.
  virtual Impl impl() const { return OTHER; }

  // Invoked by SendAllEnvelopes() to actually perform the send..
  virtual Status SendEnvelopeToBackend(Envelope&) = 0;

 private:
  friend class ClearcutV1ShippingManager;
  friend class LocalShippingManager;

  logger::InternalMetricsPtr internal_metrics_;

  // Returns a name for this ShippingManager. Useful for log messages in cases
  // where the system is working with more than one.
  //
  // Technical note: We don't want this method to be pure virtual because
  // it may be invoked via a (virtual) destructor and this can lead to a
  // C++ runtime error indicated by a crash printing the message
  // "Pure virtual function called!"
  [[nodiscard]] virtual std::string name() const { return "ShippingManager"; }
};

// A concrete subclass of ShippingManager for sending data to Clearcut, which
// is the backend used by Cobalt 1.0.
//
// Note that by default no internal logging of uploaded bytes is performed.
// You must call ResetInternalMetrics() to set up internal logging.
class ClearcutV1ShippingManager : public ShippingManager {
 public:
  ClearcutV1ShippingManager(
      util::EncryptedMessageMaker* encrypt_to_shuffler,
      util::EncryptedMessageMaker* encrypt_to_analyzer,
      std::unique_ptr<lib::clearcut::ClearcutUploaderInterface> clearcut,
      DiagnosticsInterface* diagnostics,
      int32_t log_source_id = system_data::defaultConfigurationData.GetLogSourceId(),
      size_t max_attempts_per_upload = lib::clearcut::kMaxRetries,
      std::string api_key = "cobalt-default-api-key");

  // Resets the internal metrics for the ShippingManager and the ClearcutUploader to use the
  // provided logger.
  void ResetInternalMetrics(logger::InternalMetrics* internal_metrics) override;

  Impl impl() const override { return CLEARCUTV1; }

  const logger::InternalMetrics* internal_metrics() const { return internal_metrics_.get(); }
  const lib::clearcut::ClearcutUploaderInterface* clearcut_uploader() const {
    return clearcut_.get();
  }

 private:
  Status SendEnvelopeToBackend(Envelope& envelope_to_send) override;

  Status SendEnvelopeToClearcutDestination(const Envelope& envelope, size_t envelope_size);

  [[nodiscard]] std::string name() const override { return "ClearcutV1ShippingManager"; }

  const size_t max_attempts_per_upload_;

  std::mutex clearcut_mutex_;
  std::unique_ptr<lib::clearcut::ClearcutUploaderInterface> clearcut_;

  // Interface for sending diagnostic information about the functioning of the Cobalt Core library.
  // Not owned.
  DiagnosticsInterface* diagnostics_;

  const std::string api_key_;
  util::EncryptedMessageMaker* encrypt_to_shuffler_;
  const int32_t log_source_id_;
};

// A concrete subclass of ShippingManager for capturing data locally to a file.
class LocalShippingManager : public ShippingManager {
 public:
  LocalShippingManager(util::EncryptedMessageMaker* encrypt_to_analyzer,
                       std::string output_file_path, util::FileSystem& fs);

  // We don't want to track internal metrics for LocalShippingManager
  void ResetInternalMetrics(logger::InternalMetrics* internal_metrics) override {}

 private:
  Status SendEnvelopeToBackend(Envelope& envelope_to_send) override;

  [[nodiscard]] std::string name() const override { return "LocalShippingManager"; }

  std::string output_file_path_;
  std::unique_ptr<util::FileSystem> owned_fs_;
  util::FileSystem& fs_;
};

}  // namespace cobalt::uploader

namespace cobalt::encoder {
using uploader::ClearcutV1ShippingManager;
using uploader::LocalShippingManager;
using uploader::ShippingManager;
}  // namespace cobalt::encoder

#endif  // COBALT_SRC_UPLOADER_SHIPPING_MANAGER_H_
