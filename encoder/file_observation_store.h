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
#include "third_party/protobuf/src/google/protobuf/io/zero_copy_stream_impl.h"
#include "third_party/tensorflow_statusor/statusor.h"

namespace cobalt {
namespace encoder {

// FileObservationStore uses the file system to persist observations to disk so
// we don't lose observations in case of power failure or crashes.
class FileObservationStore : public ObservationStore {
 public:
  class FS {
   public:
    // Create a directory.
    virtual bool MakeDirectory(const std::string &directory) = 0;

    // ListFiles lists the files in a directory, without including virtual
    // files like "." and "..".
    virtual tensorflow_statusor::StatusOr<std::vector<std::string>> ListFiles(
        const std::string &directory) = 0;

    // Delete a file or empty directory. Returns true on success.
    virtual bool Delete(const std::string &file) = 0;

    // Returns the size on disk of the file.
    virtual tensorflow_statusor::StatusOr<size_t> FileSize(
        const std::string &file) = 0;

    // Open a file and return the file descriptor.
    virtual tensorflow_statusor::StatusOr<int> OpenFile(const std::string &file,
                                                        bool read = true) = 0;

    // Rename a file. Returns true on success.
    virtual bool Rename(const std::string &from, const std::string &to) = 0;

    virtual ~FS() {}
  };

  class FileEnvelopeContainer : public EnvelopeContainer {
   public:
    FileEnvelopeContainer(EncryptionManager *encryption_manager, FS *fs,
                          const std::string &root_directory,
                          const std::string &fname)
        : EnvelopeContainer(encryption_manager),
          fs_(fs),
          root_directory_(root_directory),
          fnames_({fname}),
          envelope_read_(false) {}

    ~FileEnvelopeContainer();

    void MergeOutOf(EnvelopeContainer *container) override;
    const Envelope &ReadEnvelope() override;
    size_t Size() override;
    const std::set<std::string> &fnames() { return fnames_; }
    void clear() { fnames_.clear(); }

   private:
    FS *fs_;
    const std::string root_directory_;

    std::mutex mutex_;
    std::set<std::string> fnames_;
    bool envelope_read_;
    Envelope envelope_;
    std::unordered_map<std::string, ObservationBatch *> batch_map_;
  };

  FileObservationStore(EncryptionManager *encryption_manager,
                       size_t max_bytes_per_observation,
                       size_t max_bytes_per_envelope, size_t max_bytes_total,
                       size_t min_bytes_per_envelope, std::unique_ptr<FS> fs,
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
  void Delete();

 private:
  tensorflow_statusor::StatusOr<std::string> FindFinalizedFile(
      bool oldest) const;
  std::string InProgressName() const;
  std::string FinalizedName() const;
  google::protobuf::io::FileOutputStream *GetCurrentFile();
  void CloseCurrentFile();

  std::unique_ptr<FS> fs_;
  std::string root_directory_;

  mutable std::mutex write_mutex_;
  bool metadata_written_;
  std::string last_written_metadata_;
  std::unique_ptr<google::protobuf::io::FileOutputStream> current_file_;
  std::set<std::string> files_returned_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_FILE_OBSERVATION_STORE_H_
