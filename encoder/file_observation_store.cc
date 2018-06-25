// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <sys/stat.h>
#include <ctime>
#include <utility>

#include "./logging.h"
#include "encoder/file_observation_store.h"
#include "third_party/protobuf/src/google/protobuf/util/delimited_message_util.h"

namespace cobalt {
namespace encoder {

FileObservationStore::FileObservationStore(
    EncryptionManager *encryption_manager, size_t max_bytes_per_observation,
    size_t max_bytes_per_envelope, size_t max_bytes_total,
    size_t min_bytes_per_envelope, const std::string &root_directory)
    : ObservationStore(encryption_manager, max_bytes_per_observation,
                       max_bytes_per_envelope, max_bytes_total,
                       min_bytes_per_envelope),
      root_directory_(root_directory) {
  mkdir(root_directory_.c_str(), S_IRWXU | S_IRWXG | S_IRWXO);
}

ObservationStore::StoreStatus FileObservationStore::StoreMessageAndMetadata(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(write_mutex_);

  auto current_file = GetCurrentFile();
  std::ofstream::sentry s(*current_file);
  if (!s) {
    CloseCurrentFile();
    current_file = GetCurrentFile();
  }

  if (metadata->SerializeAsString() != last_written_metadata_) {
    Stored stored_metadata;
    stored_metadata.mutable_meta_data()->Swap(metadata.get());
    if (!google::protobuf::util::SerializeDelimitedToOstream(stored_metadata,
                                                             current_file)) {
      LOG(INFO) << "Unable to write metadata";
      return kWriteFailed;
    }
    last_written_metadata_ = metadata->SerializeAsString();
  }

  Stored stored_message;
  stored_message.mutable_encrypted_observation()->Swap(message.get());
  if (!google::protobuf::util::SerializeDelimitedToOstream(stored_message,
                                                           current_file)) {
    LOG(INFO) << "Unable to write message";
    return kWriteFailed;
  }

  if (current_file->tellp() >= (int64_t)max_bytes_per_envelope() ||
      current_file->tellp() == -1) {
    CloseCurrentFile();
    if (std::rename(InProgressName().c_str(), FinalizedName().c_str())) {
      return kWriteFailed;
    }
  }

  return kOk;
}

std::string FileObservationStore::FinalizedName() {
  using std::chrono::system_clock;
  auto now = std::chrono::system_clock::now();
  auto time = std::chrono::system_clock::to_time_t(now);
  char timestr[50];
  strftime(timestr, sizeof(timestr), "%F_%T.textproto", std::gmtime(&time));
  return root_directory_ + "/" + timestr;
}

std::ofstream *FileObservationStore::GetCurrentFile() {
  if (current_file_ == nullptr) {
    current_file_.reset(
        new std::ofstream(InProgressName(), std::ofstream::out));
  }
  return current_file_.get();
}

std::unique_ptr<ObservationStore::EnvelopeContainer>
FileObservationStore::GetEnvelopeContainer() {
  return nullptr;
}

void FileObservationStore::ReturnEnvelopes(
    std::deque<std::unique_ptr<ObservationStore::EnvelopeContainer>>
        envelopes) {}

size_t FileObservationStore::Size() const { return 0; }
size_t FileObservationStore::NewestEnvelopeSize() const { return 0; }
bool FileObservationStore::Empty() const { return true; }

}  // namespace encoder
}  // namespace cobalt
