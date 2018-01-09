// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_ANALYZER_CONFIG_MANAGER_H_
#define COBALT_CONFIG_ANALYZER_CONFIG_MANAGER_H_

#include <memory>
#include <mutex>

#include "config/analyzer_config.h"

namespace cobalt {
namespace config {

// AnalyzerConfigManager vends shared pointers to an AnalyzerConfig.
// The purpose of this class is to be able to update the configuration data
// pointers to which it vends.
class AnalyzerConfigManager {
 public:
  // Get a pointer to the current analyzer config. Do not cache.
  std::shared_ptr<AnalyzerConfig> GetCurrent();

  void Update();

  static std::shared_ptr<AnalyzerConfigManager> CreateFromFlagsOrDie();

  explicit AnalyzerConfigManager(std::shared_ptr<AnalyzerConfig> config,
                                 std::string cobalt_config_proto_path,
                                 std::string config_update_repository_path,
                                 std::string config_parser_bin_path);

  explicit AnalyzerConfigManager(std::shared_ptr<AnalyzerConfig> config);

 private:
  static std::unique_ptr<AnalyzerConfig> GetConfigFromFile(
      std::string config_path);

  std::shared_ptr<AnalyzerConfig> ptr_;
  std::mutex m_;
  const std::string cobalt_config_proto_path_;
  const std::string update_repository_path_;
  const std::string config_parser_bin_path_;
};

}  // namespace config
}  // namespace cobalt

#endif  // COBALT_CONFIG_ANALYZER_CONFIG_MANAGER_H_
