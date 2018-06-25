// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <ctime>
#include <regex>
#include <utility>

#include "./logging.h"
#include "encoder/file_observation_store.h"
#include "encoder/file_observation_store_internal.pb.h"
#include "third_party/protobuf/src/google/protobuf/util/delimited_message_util.h"

namespace cobalt {
namespace encoder {

using tensorflow_statusor::StatusOr;
using util::Status;
using util::StatusCode;

const char kActiveFileName[] = "in_progress.data";
const std::regex kFinalizedFileRegex(R"(\d+-\d+.data)");

FileObservationStore::FileObservationStore(
    size_t max_bytes_per_observation, size_t max_bytes_per_envelope,
    size_t max_bytes_total, size_t min_bytes_per_envelope,
    std::unique_ptr<FileObservationStore::FileSystem> fs,
    const std::string &root_directory)
    : ObservationStore(max_bytes_per_observation, max_bytes_per_envelope,
                       max_bytes_total, min_bytes_per_envelope),
      fs_(std::move(fs)),
      root_directory_(root_directory),
      active_file_name_(root_directory_ + "/" + kActiveFileName),
      random_int_(1000000, 9999999) {
  CHECK(fs_);

  // Check if root_directory_ already exists.
  if (!fs_->ListFiles(root_directory_).ok()) {
    // If it doesn't exist, create it here.
    // TODO(zmbush): If MakeDirectory doesn't work, we should fail over to
    // MemoryObservationStore.
    CHECK(fs_->MakeDirectory(root_directory_));
  }

  // If there exists an active file, it likely means that the process terminated
  // unexpectedly last time. In this case, the file should be finalized in order
  // to be Taken from the store.
  //
  // For simplicity's sake, a Rename operation is attempted while ignoring the
  // result. If the operation succeeds, then we rescued the active file.
  // Otherwise, there probably was no active file in the first place.
  fs_->Rename(active_file_name_, GenerateFinalizedName());
}

ObservationStore::StoreStatus FileObservationStore::AddEncryptedObservation(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  auto fields = protected_fields_.lock();

  auto active_file = GetActiveFile(&fields);
  auto metadata_str = metadata->SerializeAsString();

  if (!fields->metadata_written ||
      metadata_str != fields->last_written_metadata) {
    ObservationStoreRecord stored_metadata;
    stored_metadata.mutable_meta_data()->Swap(metadata.get());
    if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(
            stored_metadata, active_file)) {
      LOG(WARNING) << "Unable to write metadata to `" << active_file_name_
                   << "`";
      return kWriteFailed;
    }
    fields->metadata_written = true;
    fields->last_written_metadata = metadata_str;
  }

  ObservationStoreRecord stored_message;
  stored_message.mutable_encrypted_observation()->Swap(message.get());
  if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(
          stored_message, active_file)) {
    LOG(WARNING) << "Unable to write encrypted_observation to `"
                 << active_file_name_ << "`";
    return kWriteFailed;
  }

  if (active_file->ByteCount() >= (int64_t)max_bytes_per_envelope_) {
    auto new_name = GenerateFinalizedName();
    VLOG(4) << "In-progress file contains " << active_file->ByteCount()
            << " bytes (>= " << max_bytes_per_envelope_
            << "). Finalizing it to: `" << new_name << "`.";

    // Close the current file.
    fields->active_file = nullptr;
    fields->active_fstream = nullptr;
    fields->metadata_written = false;

    if (!fs_->Rename(active_file_name_, new_name)) {
      LOG(WARNING) << "Unable to rename `" << active_file_name_ << "` to `"
                   << new_name << "`";
      return kWriteFailed;
    }
  }

  return kOk;
}

std::string FileObservationStore::GenerateFinalizedName() const {
  auto now = std::chrono::system_clock::now().time_since_epoch().count();
  std::stringstream ss;
  ss << root_directory_ << "/" << now << "-" << random_int_(random_dev_)
     << ".data";
  return ss.str();
}

google::protobuf::io::OstreamOutputStream *FileObservationStore::GetActiveFile(
    util::ProtectedFields<Fields>::LockedFieldsPtr *fields) {
  if ((*fields)->active_file == nullptr) {
    (*fields)->active_fstream.reset(
        new std::ofstream(active_file_name_, std::ofstream::out));
    (*fields)->active_file.reset(new google::protobuf::io::OstreamOutputStream(
        (*fields)->active_fstream.get()));
  }
  return (*fields)->active_file.get();
}

StatusOr<std::string> FileObservationStore::GetOldestFinalizedFile() const {
  std::string found_file_name;
  auto fields = protected_fields_.const_lock();
  auto files_or = fs_->ListFiles(root_directory_);
  if (!files_or.ok()) {
    return files_or.status();
  }
  for (auto file : files_or.ConsumeValueOrDie()) {
    if (!std::regex_match(file, kFinalizedFileRegex)) {
      continue;
    }

    if (fields->files_taken.find(file) == fields->files_taken.end()) {
      if (found_file_name == "") {
        found_file_name = file;
      } else {
        auto result = strcmp(file.c_str(), found_file_name.c_str());
        if (result < 0) {
          found_file_name = file;
        }
      }
    }
  }
  if (found_file_name == "") {
    return Status(StatusCode::NOT_FOUND, "No finalized file");
  }
  return found_file_name;
}

std::unique_ptr<ObservationStore::EnvelopeHolder>
FileObservationStore::TakeNextEnvelopeHolder() {
  auto oldest_file_name_or = GetOldestFinalizedFile();
  if (!oldest_file_name_or.ok()) {
    return nullptr;
  }

  auto oldest_file_name = oldest_file_name_or.ConsumeValueOrDie();
  auto fields = protected_fields_.lock();
  fields->files_taken.insert(oldest_file_name);
  return std::make_unique<FileEnvelopeHolder>(fs_.get(), root_directory_,
                                              oldest_file_name);
}

void FileObservationStore::ReturnEnvelopeHolder(
    std::unique_ptr<ObservationStore::EnvelopeHolder> envelope) {
  std::unique_ptr<FileObservationStore::FileEnvelopeHolder> env(
      static_cast<FileObservationStore::FileEnvelopeHolder *>(
          envelope.release()));

  auto fields = protected_fields_.lock();
  for (auto file_name : env->file_names()) {
    fields->files_taken.erase(file_name);
  }
  env->clear();
}

size_t FileObservationStore::Size() const {
  size_t size = 0;
  auto files_or = fs_->ListFiles(root_directory_);
  if (!files_or.ok()) {
    return 0;
  }
  for (auto file : files_or.ConsumeValueOrDie()) {
    if (!std::regex_match(file, kFinalizedFileRegex)) {
      continue;
    }
    auto fields = protected_fields_.const_lock();
    if (fields->files_taken.find(file) == fields->files_taken.end()) {
      auto size_or = fs_->FileSize(root_directory_ + "/" + file);
      if (size_or.ok()) {
        size += size_or.ConsumeValueOrDie();
      }
    }
  }
  return size;
}

bool FileObservationStore::Empty() const {
  auto files_or = fs_->ListFiles(root_directory_);
  if (!files_or.ok()) {
    return true;
  }
  for (auto file : files_or.ConsumeValueOrDie()) {
    auto fields = protected_fields_.const_lock();
    if (std::regex_match(file, kFinalizedFileRegex) &&
        fields->files_taken.find(file) == fields->files_taken.end()) {
      return false;
    }
  }
  return true;
}

void FileObservationStore::Delete() {
  auto files_or = fs_->ListFiles(root_directory_);
  if (files_or.ok()) {
    for (auto file : files_or.ConsumeValueOrDie()) {
      fs_->Delete(root_directory_ + "/" + file);
    }
  }
  fs_->Delete(root_directory_);
}

FileObservationStore::FileEnvelopeHolder::~FileEnvelopeHolder() {
  for (auto file_name : file_names_) {
    std::remove((root_directory_ + "/" + file_name).c_str());
  }
}

void FileObservationStore::FileEnvelopeHolder::MergeWith(
    std::unique_ptr<EnvelopeHolder> container) {
  std::unique_ptr<FileEnvelopeHolder> file_container(
      static_cast<FileEnvelopeHolder *>(container.release()));

  file_names_.insert(file_container->file_names_.begin(),
                     file_container->file_names_.end());

  file_container->file_names_.clear();

  batch_map_.clear();
  envelope_.Clear();
  envelope_read_ = false;
}

const Envelope &FileObservationStore::FileEnvelopeHolder::GetEnvelope() {
  if (envelope_read_) {
    return envelope_;
  }

  std::string serialized_metadata;
  ObservationBatch *current_batch;

  ObservationStoreRecord stored;

  for (auto file_name : file_names_) {
    std::ifstream ifs(root_directory_ + "/" + file_name, std::ifstream::in);
    google::protobuf::io::IstreamInputStream iis(&ifs);

    bool clean_eof;
    while (google::protobuf::util::ParseDelimitedFromZeroCopyStream(
        &stored, &iis, &clean_eof)) {
      if (stored.has_meta_data()) {
        std::unique_ptr<ObservationMetadata> current_metadata(
            stored.release_meta_data());
        current_metadata->SerializeToString(&serialized_metadata);

        auto iter = batch_map_.find(serialized_metadata);
        if (iter != batch_map_.end()) {
          current_batch = iter->second;
        } else {
          current_batch = envelope_.add_batch();
          current_batch->set_allocated_meta_data(current_metadata.release());
          batch_map_[serialized_metadata] = current_batch;
        }
      } else if (stored.has_encrypted_observation()) {
        current_batch->add_encrypted_observation()->Swap(
            stored.mutable_encrypted_observation());
      }
    }
  }
  envelope_read_ = true;
  return envelope_;
}

size_t FileObservationStore::FileEnvelopeHolder::Size() {
  size_t size = 0;
  for (auto file_name : file_names_) {
    auto size_or = fs_->FileSize(root_directory_ + "/" + file_name);
    if (size_or.ok()) {
      size += size_or.ConsumeValueOrDie();
    }
  }
  return size;
}

}  // namespace encoder
}  // namespace cobalt
