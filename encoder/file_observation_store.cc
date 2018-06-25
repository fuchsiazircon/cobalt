// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <ctime>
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

const char kInProgressFilename[] = "in_progress.textproto";

FileObservationStore::FileObservationStore(
    size_t max_bytes_per_observation, size_t max_bytes_per_envelope,
    size_t max_bytes_total, size_t min_bytes_per_envelope,
    std::unique_ptr<FileObservationStore::FileSystem> fs,
    const std::string &root_directory)
    : ObservationStore(max_bytes_per_observation, max_bytes_per_envelope,
                       max_bytes_total, min_bytes_per_envelope),
      fs_(std::move(fs)),
      root_directory_(root_directory),
      metadata_written_(false) {
  CHECK(fs_);

  // Check if root_directory_ already exists.
  if (!fs_->ListFiles(root_directory_).ok()) {
    // If it doesn't exist, create it here.
    CHECK(fs_->MakeDirectory(root_directory_));
  }

  // If there exists an in progress file, it likely means that the encoder was
  // closed unexpectedly. In this case, the file should be finalized in order to
  // be Taken from the store.
  //
  // For simplicity's sake, a Rename operation is attempted while ignoring the
  // result. If the operation succeeds, then we rescued the in progress file.
  // Otherwise, there probably was no in progress file in the first place.
  fs_->Rename(InProgressName(), FinalizedName());
}

ObservationStore::StoreStatus FileObservationStore::AddEncryptedObservation(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(write_mutex_);

  auto current_file = GetCurrentFile();

  if (!metadata_written_ ||
      metadata->SerializeAsString() != last_written_metadata_) {
    ObservationStoreRecord stored_metadata;
    stored_metadata.mutable_meta_data()->Swap(metadata.get());
    if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(
            stored_metadata, current_file)) {
      LOG(WARNING) << "Unable to write metadata to `" << InProgressName()
                   << "`";
      return kWriteFailed;
    }
    metadata_written_ = true;
    last_written_metadata_ = metadata->SerializeAsString();
  }

  ObservationStoreRecord stored_message;
  stored_message.mutable_encrypted_observation()->Swap(message.get());
  if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(
          stored_message, current_file)) {
    LOG(WARNING) << "Unable to write encrypted_observation to `"
                 << InProgressName() << "`";
    return kWriteFailed;
  }

  if (current_file->ByteCount() >= (int64_t)max_bytes_per_envelope_) {
    auto new_name = FinalizedName();
    VLOG(4) << "In-progress file contains " << current_file->ByteCount()
            << " bytes (>= " << max_bytes_per_envelope_
            << "). Finalizing it to: `" << new_name << "`.";

    // Close the current file.
    current_file_ = nullptr;
    current_fstream_ = nullptr;
    metadata_written_ = false;

    if (!fs_->Rename(InProgressName(), new_name)) {
      LOG(WARNING) << "Unable to rename `" << InProgressName() << "` to `"
                   << new_name << "`";
      return kWriteFailed;
    }
  }

  return kOk;
}

std::string FileObservationStore::InProgressName() const {
  std::stringstream ss;
  ss << root_directory_ << "/" << kInProgressFilename;
  return ss.str();
}

std::string FileObservationStore::FinalizedName() const {
  auto now = std::chrono::system_clock::now().time_since_epoch().count();
  std::stringstream ss;
  ss << root_directory_ << "/" << now << ".textproto";
  return ss.str();
}

google::protobuf::io::OstreamOutputStream *
FileObservationStore::GetCurrentFile() {
  if (current_file_ == nullptr) {
    current_fstream_.reset(
        new std::ofstream(InProgressName(), std::ofstream::out));
    current_file_.reset(
        new google::protobuf::io::OstreamOutputStream(current_fstream_.get()));
  }
  return current_file_.get();
}

StatusOr<std::string> FileObservationStore::FindFinalizedFile() const {
  std::string found_fname;
  auto files_or = fs_->ListFiles(root_directory_);
  if (!files_or.ok()) {
    return files_or.status();
  }
  for (auto file : files_or.ConsumeValueOrDie()) {
    if (file == kInProgressFilename) {
      continue;
    }
    if (files_returned_.find(file) == files_returned_.end()) {
      if (found_fname == "") {
        found_fname = file;
      } else {
        auto result = strcmp(file.c_str(), found_fname.c_str());
        if (result < 0) {
          found_fname = file;
        }
      }
    }
  }
  if (found_fname == "") {
    return Status(StatusCode::NOT_FOUND, "No finalized file");
  }
  return found_fname;
}

std::unique_ptr<ObservationStore::EnvelopeHolder>
FileObservationStore::TakeNextEnvelopeHolder() {
  std::unique_lock<std::mutex> lock(write_mutex_);

  auto oldest_fname_or = FindFinalizedFile();
  if (!oldest_fname_or.ok()) {
    return nullptr;
  }

  auto oldest_fname = oldest_fname_or.ConsumeValueOrDie();
  files_returned_.insert(oldest_fname);
  return std::make_unique<FileEnvelopeHolder>(fs_.get(), root_directory_,
                                              oldest_fname);
}

void FileObservationStore::ReturnEnvelopeHolder(
    std::unique_ptr<ObservationStore::EnvelopeHolder> envelope) {
  std::unique_ptr<FileObservationStore::FileEnvelopeHolder> env(
      static_cast<FileObservationStore::FileEnvelopeHolder *>(
          envelope.release()));

  for (auto fname : env->fnames()) {
    files_returned_.erase(fname);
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
    if (file == kInProgressFilename) {
      continue;
    }
    if (files_returned_.find(file) == files_returned_.end()) {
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
    if (file != kInProgressFilename &&
        files_returned_.find(file) == files_returned_.end()) {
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
  std::unique_lock<std::mutex> lock(mutex_);

  for (auto fname : fnames_) {
    std::remove((root_directory_ + "/" + fname).c_str());
  }
}

void FileObservationStore::FileEnvelopeHolder::MergeWith(
    std::unique_ptr<EnvelopeHolder> container) {
  std::unique_lock<std::mutex> lock(mutex_);

  std::unique_ptr<FileEnvelopeHolder> file_container(
      static_cast<FileEnvelopeHolder *>(container.release()));
  fnames_.insert(file_container->fnames_.begin(),
                 file_container->fnames_.end());

  file_container->fnames_.clear();

  batch_map_.clear();
  envelope_.Clear();
  envelope_read_ = false;
}

const Envelope &FileObservationStore::FileEnvelopeHolder::GetEnvelope() {
  std::unique_lock<std::mutex> lock(mutex_);

  if (envelope_read_) {
    return envelope_;
  }

  std::string serialized_metadata;
  ObservationBatch *current_batch;

  ObservationStoreRecord stored;

  for (auto fname : fnames_) {
    std::ifstream ifs(root_directory_ + "/" + fname, std::ifstream::in);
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
  std::unique_lock<std::mutex> lock(mutex_);

  size_t size = 0;
  for (auto fname : fnames_) {
    auto size_or = fs_->FileSize(root_directory_ + "/" + fname);
    if (size_or.ok()) {
      size += size_or.ConsumeValueOrDie();
    }
  }
  return size;
}

}  // namespace encoder
}  // namespace cobalt
