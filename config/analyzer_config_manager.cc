// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/analyzer_config_manager.h"

#include <errno.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fstream>
#include <memory>
#include <mutex>
#include <utility>

#include "config/analyzer_config.h"
#include "config/cobalt_config.pb.h"
#include "gflags/gflags.h"
#include "glog/logging.h"

namespace cobalt {
namespace config {

DEFINE_string(cobalt_config_proto_path, "",
              "Location on disk of the serialized CobaltConfig proto from "
              "which the Report Master's configuration is to be read.");
DEFINE_string(config_update_repository_path, "",
              "Repository from which the configuration must be updated.");
DEFINE_string(config_parser_bin_path, "/usr/local/bin/config_parser",
              "Location on disk of the configuration parser.");

AnalyzerConfigManager::AnalyzerConfigManager(
    std::shared_ptr<AnalyzerConfig> config,
    std::string cobalt_config_proto_path,
    std::string config_update_repository_path,
    std::string config_parser_bin_path)
    : cobalt_config_proto_path_(cobalt_config_proto_path),
      update_repository_path_(config_update_repository_path),
      config_parser_bin_path_(config_parser_bin_path) {
  ptr_ = config;
}

AnalyzerConfigManager::AnalyzerConfigManager(
    std::shared_ptr<AnalyzerConfig> config) {
  ptr_ = config;
}

std::shared_ptr<AnalyzerConfig> AnalyzerConfigManager::GetCurrent() {
  std::lock_guard<std::mutex> lock(m_);
  return ptr_;
}

std::shared_ptr<AnalyzerConfigManager>
AnalyzerConfigManager::CreateFromFlagsOrDie() {
  LOG(INFO) << "AnalyzerConfigManager::CreateFromFlagsOrDie";
  if (FLAGS_cobalt_config_proto_path.empty()) {
    auto config = AnalyzerConfig::CreateFromFlagsOrDie();
    return std::shared_ptr<AnalyzerConfigManager>(
        new AnalyzerConfigManager(std::move(config)));
  }

  LOG(INFO) << "New config!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!";
  auto config = GetConfigFromFile(FLAGS_cobalt_config_proto_path);
  if (!config) {
    LOG(FATAL) << "Could not load the initial configuration.";
  }
  LOG(INFO) << "Initial config was loaded!!!!!";

  auto manager =
      std::shared_ptr<AnalyzerConfigManager>(new AnalyzerConfigManager(
          std::move(config), FLAGS_cobalt_config_proto_path,
          FLAGS_config_update_repository_path, FLAGS_config_parser_bin_path));
  manager->Update();
  return manager;
}

void AnalyzerConfigManager::Update() {
  if (update_repository_path_.size() == 0) {
    return;
  }

  LOG(INFO) << "Updating configuration from " << update_repository_path_;

  const char* argv[] = {
      "-repo_url",    update_repository_path_.data(),
      "-output_file", cobalt_config_proto_path_.data(),
      nullptr,
  };
  char* env[] = {};
  pid_t pid;
  posix_spawnattr_t spawnattr;

  posix_spawnattr_init(&spawnattr);

  // Force the spawned process to be in its own process group so the parent
  // process (the report master) doesn't get killed if the child gets killed.
  posix_spawnattr_setflags(&spawnattr, POSIX_SPAWN_SETPGROUP);
  posix_spawnattr_setpgroup(&spawnattr, 0);

  int status = posix_spawn(&pid, config_parser_bin_path_.c_str(), nullptr,
                           &spawnattr, const_cast<char* const*>(argv), env);

  if (0 != status) {
    LOG(ERROR) << "Error calling config_parser at " << config_parser_bin_path_;
    return;
  }

  do {
    errno = 0;
    LOG(INFO) << "About to waitpid!!!!!!!!!!!!!!!! Waiting for " << pid;
    if (waitpid(pid, &status, 0) != pid) {
      LOG(ERROR) << "Error waiting for config_parser: " << strerror(errno);
      return;
    }
  } while (!WIFEXITED(status) && !WIFSIGNALED(status));

  if (WIFSIGNALED(status) || 0 != WEXITSTATUS(status)) {
    LOG(ERROR) << "Error calling config_parser at " << config_parser_bin_path_;
    return;
  }

  LOG(INFO) << "Done getting updated config from " << update_repository_path_;
  LOG(INFO) << "status: " << status << " exit status: " << WEXITSTATUS(status);

  auto config = GetConfigFromFile(cobalt_config_proto_path_);
  std::lock_guard<std::mutex> lock(m_);
  ptr_.reset(config.release());
}

std::unique_ptr<AnalyzerConfig> AnalyzerConfigManager::GetConfigFromFile(
    std::string config_path) {
  // If a file containing a serialized CobaltConfig is specified, we load the
  // initial configuration from that file.
  std::ifstream config_file_stream;
  config_file_stream.open(config_path);
  if (!config_file_stream) {
    LOG(ERROR) << "Could not open config proto: " << config_path;
    return nullptr;
  }

  CobaltConfig cobalt_config;
  if (!cobalt_config.ParseFromIstream(&config_file_stream)) {
    LOG(ERROR) << "Could not parse config proto: " << config_path;
    return nullptr;
  }

  auto config = AnalyzerConfig::CreateFromCobaltConfigProto(&cobalt_config);
  if (!config) {
    LOG(ERROR) << "Error creating AnalyzerConfig: " << config_path;
    return nullptr;
  }

  return config;
}

}  // namespace config
}  // namespace cobalt
