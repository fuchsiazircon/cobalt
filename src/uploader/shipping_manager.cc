// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/uploader/shipping_manager.h"

#include <mutex>
#include <utility>

#include "src/lib/util/protected_fields.h"
#include "src/logger/internal_metrics_config.cb.h"
#include "src/logger/logger_interface.h"
#include "src/logging.h"
#include "src/pb/clearcut_extensions.pb.h"
#include "src/public/lib/registry_identifiers.h"
#include "third_party/protobuf/src/google/protobuf/util/delimited_message_util.h"

namespace cobalt::uploader {

using cobalt::clearcut_extensions::LogEventExtension;

ShippingManager::ShippingManager() {}

ClearcutV1ShippingManager::ClearcutV1ShippingManager(
    // TODO(fxbug.dev/85571): NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    util::EncryptedMessageMaker* encrypt_to_shuffler,
    util::EncryptedMessageMaker* encrypt_to_analyzer,
    std::unique_ptr<lib::clearcut::ClearcutUploaderInterface> clearcut,
    DiagnosticsInterface* diagnostics,
    // TODO(fxbug.dev/85571): NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    int32_t log_source_id, size_t max_attempts_per_upload, std::string api_key)
    : ShippingManager(),
      max_attempts_per_upload_(max_attempts_per_upload),
      clearcut_(std::move(clearcut)),
      diagnostics_(diagnostics),
      api_key_(std::move(api_key)),
      encrypt_to_shuffler_(encrypt_to_shuffler),
      log_source_id_(log_source_id) {}

void ClearcutV1ShippingManager::ResetInternalMetrics(logger::InternalMetrics* internal_metrics) {
  internal_metrics_.reset(internal_metrics);
  clearcut_->ResetInternalMetrics(internal_metrics);
}

Status ClearcutV1ShippingManager::SendEnvelopeToBackend(Envelope& envelope) {
  envelope.set_api_key(api_key_);

  Status status = SendEnvelopeToClearcutDestination(envelope, envelope.ByteSizeLong());
  if (diagnostics_ != nullptr) {
    diagnostics_->SentObservationResult(status);
  }
  if (!status.ok()) {
    VLOG(4) << name() << ": Cobalt send to Shuffler failed: (" << status.error_code() << ") "
            << status.error_message() << ". Observations have been re-enqueued for later.";
  }
  return status;
}

Status ClearcutV1ShippingManager::SendEnvelopeToClearcutDestination(const Envelope& envelope,
                                                                    size_t envelope_size) {
  auto log_extension = std::make_unique<LogEventExtension>();

  if (!encrypt_to_shuffler_->Encrypt(envelope,
                                     log_extension->mutable_cobalt_encrypted_envelope())) {
    LOG_FIRST_N(ERROR, 10) << "Failed to encrypt an envelope to the shuffler. Dropping envelope.";
    return Status::OkStatus();
  }

  for (const auto& observation_batch : envelope.batch()) {
    const auto& metadata = observation_batch.meta_data();
    internal_metrics_->BytesUploaded(
        logger::PerProjectBytesUploadedMigratedMetricDimensionStatus::Attempted,
        observation_batch.ByteSizeLong(),
        lib::ProjectIdentifier(lib::CustomerIdentifier(metadata.customer_id()),
                               metadata.project_id()));
  }

  VLOG(5) << name() << " worker: Sending Envelope of size " << envelope_size
          << " bytes to clearcut.";

  lib::clearcut::LogRequest request;
  request.set_log_source(log_source_id_);
  request.add_log_event()->SetAllocatedExtension(LogEventExtension::ext, log_extension.release());

  Status status;
  {
    std::lock_guard<std::mutex> lock(clearcut_mutex_);
    status = clearcut_->UploadEvents(&request, static_cast<int32_t>(max_attempts_per_upload_));
  }
  if (status.ok()) {
    VLOG(4) << name() << "::SendEnvelopeToBackend: OK";

    for (const auto& observation_batch : envelope.batch()) {
      const auto& metadata = observation_batch.meta_data();
      internal_metrics_->BytesUploaded(
          logger::PerProjectBytesUploadedMigratedMetricDimensionStatus::Succeeded,
          observation_batch.GetCachedSize(),
          lib::ProjectIdentifier(lib::CustomerIdentifier(metadata.customer_id()),
                                 metadata.project_id()));
    }
  }
  return status;
}

LocalShippingManager::LocalShippingManager(util::EncryptedMessageMaker* encrypt_to_analyzer,
                                           std::string output_file_path, util::FileSystem& fs)
    : ShippingManager(), output_file_path_(std::move(output_file_path)), fs_(fs) {}

Status LocalShippingManager::SendEnvelopeToBackend(Envelope& envelope) {
  VLOG(5) << name() << " worker: Saving Envelope of size " << envelope.ByteSizeLong()
          << " bytes to local file.";

  Status status = Status::OkStatus();

  auto ofs = fs_.NewProtoOutputStream(output_file_path_, /*append=*/true);
  if (ofs.ok()) {
    auto proto_output_stream = std::move(ofs.value());
    if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(envelope,
                                                                    proto_output_stream.get())) {
      VLOG(4) << name() << ": Unable to write Envelope to local file: " << output_file_path_;
    }
  }

  if (status.ok()) {
    VLOG(4) << name() << "::SendEnvelopeToBackend: OK";
    return status;
  }

  VLOG(4) << name() << ": Cobalt save to local file failed: (" << status.error_code() << ") "
          << status.error_message() << ". Observations have been re-enqueued for later.";
  return status;
}

}  // namespace cobalt::uploader
