// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_POSIX_FS_H_
#define COBALT_ENCODER_POSIX_FS_H_

#include <string>
#include <vector>

#include "encoder/file_observation_store.h"

namespace cobalt {
namespace encoder {

class PosixFS : public FileObservationStore::FS {
 public:
  bool MakeDirectory(const std::string &directory) override;
  tensorflow_statusor::StatusOr<std::vector<std::string>> ListFiles(
      const std::string &directory) override;
  bool Delete(const std::string &file) override;
  tensorflow_statusor::StatusOr<size_t> FileSize(
      const std::string &file) override;
  tensorflow_statusor::StatusOr<int> OpenFile(const std::string &file,
                                              bool read = true) override;
  bool Rename(const std::string &from, const std::string &to) override;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_POSIX_FS_H_
