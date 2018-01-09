// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/analyzer_config_manager.h"

#include <cstdlib>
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
  if (FLAGS_cobalt_config_proto_path.empty()) {
    auto config = AnalyzerConfig::CreateFromFlagsOrDie();
    return std::shared_ptr<AnalyzerConfigManager>(
        new AnalyzerConfigManager(std::move(config)));
  }

  auto config = GetConfigFromFile(FLAGS_cobalt_config_proto_path);
  if (!config) {
    LOG(FATAL) << "Could not load the initial configuration.";
  }

  return std::shared_ptr<AnalyzerConfigManager>(new AnalyzerConfigManager(
      std::move(config), FLAGS_config_update_repository_path,
      FLAGS_config_parser_bin_path, FLAGS_cobalt_config_proto_path));
}

void AnalyzerConfigManager::Update() {
  if (update_repository_path_.size() == 0) {
    return;
  }

  LOG(INFO) << "Updating configuration from " << update_repository_path_;

  std::string cmd = config_parser_bin_path_ +
                    " -repo_url=" + update_repository_path_ +
                    " -output_file=" + cobalt_config_proto_path_;

  int status = std::system(cmd.c_str());
  if (status != 0) {
    LOG(ERROR) << "Error updating configuration.";
    return;
  }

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
