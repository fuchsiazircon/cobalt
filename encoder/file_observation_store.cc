// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <ctime>
#include <utility>

#include "./logging.h"
#include "encoder/file_observation_store.h"
#include "third_party/protobuf/src/google/protobuf/util/delimited_message_util.h"

namespace cobalt {
namespace encoder {

using tensorflow_statusor::StatusOr;
using util::Status;
using util::StatusCode;

const std::string kInProgressFilename = "in_progress.textproto";

FileObservationStore::FileObservationStore(
    EncryptionManager *encryption_manager, size_t max_bytes_per_observation,
    size_t max_bytes_per_envelope, size_t max_bytes_total,
    size_t min_bytes_per_envelope, std::unique_ptr<FileObservationStore::FS> fs,
    const std::string &root_directory)
    : ObservationStore(encryption_manager, max_bytes_per_observation,
                       max_bytes_per_envelope, max_bytes_total,
                       min_bytes_per_envelope),
      fs_(std::move(fs)),
      root_directory_(root_directory),
      metadata_written_(false) {
  CHECK(fs_);
  fs_->MakeDirectory(root_directory_);
}

ObservationStore::StoreStatus FileObservationStore::StoreMessageAndMetadata(
    std::unique_ptr<EncryptedMessage> message,
    std::unique_ptr<ObservationMetadata> metadata) {
  std::unique_lock<std::mutex> lock(write_mutex_);

  auto current_file = GetCurrentFile();

  if (!metadata_written_ ||
      metadata->SerializeAsString() != last_written_metadata_) {
    Stored stored_metadata;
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

  Stored stored_message;
  stored_message.mutable_encrypted_observation()->Swap(message.get());
  if (!google::protobuf::util::SerializeDelimitedToZeroCopyStream(
          stored_message, current_file)) {
    LOG(WARNING) << "Unable to write encrypted_observation to `"
                 << InProgressName() << "`";
    return kWriteFailed;
  }

  if (current_file->ByteCount() >= (int64_t)max_bytes_per_envelope()) {
    auto new_name = FinalizedName();
    LOG(INFO) << "In-progress file contains " << current_file->ByteCount()
              << " bytes (>= " << max_bytes_per_envelope()
              << "). Finalizing it to: `" << new_name << "`.";

    CloseCurrentFile();
    if (!fs_->Rename(InProgressName(), new_name)) {
      LOG(WARNING) << "Unable to rename `" << InProgressName() << "` to `"
                   << new_name << "`";
      return kWriteFailed;
    }
  }

  return kOk;
}

void FileObservationStore::CloseCurrentFile() {
  current_file_->Close();
  current_file_ = nullptr;
  metadata_written_ = false;
}

std::string FileObservationStore::InProgressName() const {
  return root_directory_ + kInProgressFilename;
}

std::string FileObservationStore::FinalizedName() const {
  auto now = std::chrono::system_clock::now().time_since_epoch().count();
  std::stringstream ss;
  ss << root_directory_ << "/" << now << ".textproto";
  return ss.str();
}

google::protobuf::io::FileOutputStream *FileObservationStore::GetCurrentFile() {
  if (current_file_ == nullptr) {
    current_file_.reset(new google::protobuf::io::FileOutputStream(
        fs_->OpenFile(InProgressName(), false).ConsumeValueOrDie()));
  }
  return current_file_.get();
}

StatusOr<std::string> FileObservationStore::FindFinalizedFile(
    bool oldest) const {
  std::string found_fname;
  for (auto file : fs_->ListFiles(root_directory_).ConsumeValueOrDie()) {
    if (file == kInProgressFilename) {
      continue;
    }
    if (files_returned_.find(file) == files_returned_.end()) {
      if (found_fname == "") {
        found_fname = file;
      } else {
        auto result = strcmp(file.c_str(), found_fname.c_str());
        if ((oldest && result < 0) || (!oldest && result > 0)) {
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

std::unique_ptr<ObservationStore::EnvelopeContainer>
FileObservationStore::GetEnvelopeContainer() {
  auto oldest_fname_or = FindFinalizedFile(true);
  if (!oldest_fname_or.ok()) {
    return nullptr;
  }

  auto oldest_fname = oldest_fname_or.ConsumeValueOrDie();
  files_returned_.insert(oldest_fname);
  return std::make_unique<FileEnvelopeContainer>(encryption_manager_, fs_.get(),
                                                 root_directory_, oldest_fname);
}

void FileObservationStore::ReturnEnvelopes(
    std::deque<std::unique_ptr<ObservationStore::EnvelopeContainer>>
        envelopes) {
  for (auto &envelope : envelopes) {
    std::unique_ptr<FileObservationStore::FileEnvelopeContainer> env(
        static_cast<FileObservationStore::FileEnvelopeContainer *>(
            envelope.release()));
    for (auto fname : env->fnames()) {
      files_returned_.erase(fname);
    }
    env->clear();
  }
}

size_t FileObservationStore::Size() const {
  size_t size = 0;
  for (auto file : fs_->ListFiles(root_directory_).ConsumeValueOrDie()) {
    if (file == kInProgressFilename) {
      continue;
    }
    if (files_returned_.find(file) == files_returned_.end()) {
      size += fs_->FileSize(root_directory_ + "/" + file).ConsumeValueOrDie();
    }
  }
  return size;
}

size_t FileObservationStore::NewestEnvelopeSize() const {
  auto newest_fname_or = FindFinalizedFile(false);
  if (!newest_fname_or.ok()) {
    return 0;
  }

  auto newest_fname = newest_fname_or.ConsumeValueOrDie();
  return fs_->FileSize(root_directory_ + "/" + newest_fname)
      .ConsumeValueOrDie();
}

bool FileObservationStore::Empty() const {
  for (auto file : fs_->ListFiles(root_directory_).ConsumeValueOrDie()) {
    if (file == kInProgressFilename) {
      if (current_file_ && current_file_->ByteCount() > 0) {
        return false;
      }
    } else {
      return false;
    }
  }
  return true;
}

void FileObservationStore::Delete() {
  for (auto file : fs_->ListFiles(root_directory_).ConsumeValueOrDie()) {
    fs_->Delete(root_directory_ + "/" + file);
  }
  fs_->Delete(root_directory_);
}

FileObservationStore::FileEnvelopeContainer::~FileEnvelopeContainer() {
  std::unique_lock<std::mutex> lock(mutex_);

  for (auto fname : fnames_) {
    std::remove((root_directory_ + "/" + fname).c_str());
  }
}

void FileObservationStore::FileEnvelopeContainer::MergeOutOf(
    EnvelopeContainer *container) {
  std::unique_lock<std::mutex> lock(mutex_);

  auto file_container = static_cast<FileEnvelopeContainer *>(container);
  fnames_.insert(file_container->fnames_.begin(),
                 file_container->fnames_.end());

  file_container->fnames_.clear();

  batch_map_.clear();
  envelope_.Clear();
  envelope_read_ = false;
}

const Envelope &FileObservationStore::FileEnvelopeContainer::ReadEnvelope() {
  std::unique_lock<std::mutex> lock(mutex_);

  if (envelope_read_) {
    return envelope_;
  }

  std::string serialized_metadata;
  ObservationBatch *current_batch;

  Stored stored;

  for (auto fname : fnames_) {
    google::protobuf::io::FileInputStream fis(
        fs_->OpenFile(root_directory_ + "/" + fname, true).ConsumeValueOrDie());
    bool clean_eof;
    while (google::protobuf::util::ParseDelimitedFromZeroCopyStream(
        &stored, &fis, &clean_eof)) {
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

size_t FileObservationStore::FileEnvelopeContainer::Size() {
  std::unique_lock<std::mutex> lock(mutex_);

  size_t size = 0;
  for (auto fname : fnames_) {
    size += fs_->FileSize(root_directory_ + "/" + fname).ConsumeValueOrDie();
  }
  return size;
}

}  // namespace encoder
}  // namespace cobalt
