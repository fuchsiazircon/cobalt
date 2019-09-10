// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/lib/util/posix_file_system.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>

#include <fstream>
#include <ios>
#include <map>
#include <memory>
#include <sstream>
#include <streambuf>

#include "src/lib/util/file_system.h"

namespace cobalt::util {

using statusor::StatusOr;
using util::Status;
using util::StatusCode;

bool PosixFileSystem::MakeDirectory(const std::string &directory) {
  return mkdir(directory.c_str(), S_IRWXU | S_IRWXG | S_IRWXO) == 0;
}

class CloseDir {
 public:
  void operator()(DIR *dir) { closedir(dir); }
};

StatusOr<std::vector<std::string>> PosixFileSystem::ListFiles(const std::string &directory) {
  std::vector<std::string> files;
  std::unique_ptr<DIR, CloseDir> dir(opendir(directory.c_str()), CloseDir());
  struct dirent *ent;
  if (dir != nullptr) {
    while ((ent = readdir(dir.get())) != nullptr) {
      if (ent->d_name[0] == '.' && (ent->d_name[1] == '.' || ent->d_name[1] == '\0')) {
        continue;
      }
      files.emplace_back(ent->d_name);
    }
  } else {
    std::stringstream ss;
    ss << "Unable to open directory [" << directory << "]: " << errno;
    return Status(StatusCode::INTERNAL, ss.str());
  }

  return files;
}

bool PosixFileSystem::Delete(const std::string &file) { return std::remove(file.c_str()) == 0; }

StatusOr<size_t> PosixFileSystem::FileSize(const std::string &file) {
  struct stat st;
  if (stat(file.c_str(), &st) != 0) {
    std::stringstream ss;
    ss << "Unable to stat file [" << file << "]: " << std::strerror(errno) << "[" << errno << "]";
    return Status(StatusCode::INTERNAL, ss.str());
  }
  return st.st_size;
}

bool PosixFileSystem::FileExists(const std::string &file) {
  struct stat buffer;
  return (stat(file.c_str(), &buffer) == 0);
}

bool PosixFileSystem::Rename(const std::string &from, const std::string &to) {
  return std::rename(from.c_str(), to.c_str()) == 0;
}

namespace {

class PosixInputStream : public FileSystem::InputStream {
 public:
  explicit PosixInputStream(const std::string &file) : FileSystem::InputStream(&buffer_) {
    buffer_.open(file, std::ios::in);
  }

  bool is_open() override { return buffer_.is_open(); }
  void close() override { buffer_.close(); }

 private:
  std::filebuf buffer_;
};

class PosixOutputStream : public FileSystem::OutputStream {
 public:
  explicit PosixOutputStream(const std::string &file) : FileSystem::OutputStream(&buffer_) {
    buffer_.open(file, std::ios::out | std::ios::app);
  }

  bool is_open() override { return buffer_.is_open(); }
  void close() override { buffer_.close(); }

 private:
  std::filebuf buffer_;
};

}  // namespace

std::unique_ptr<FileSystem::InputStream> PosixFileSystem::Istream(const std::string &file) {
  return std::make_unique<PosixInputStream>(file);
}

std::unique_ptr<FileSystem::OutputStream> PosixFileSystem::Ostream(const std::string &file) {
  return std::make_unique<PosixOutputStream>(file);
}

}  // namespace cobalt::util
