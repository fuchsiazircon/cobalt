// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_PROJECT_CONTEXT_FACTORY_H_
#define COBALT_LOGGER_PROJECT_CONTEXT_FACTORY_H_

#include <memory>

#include "config/metric_definition.pb.h"
#include "config/project.pb.h"
#include "config/project_configs.h"
#include "encoder/project_context.h"
#include "logger/project_context.h"

namespace cobalt {
namespace logger {

class ProjectContextFactory {
 public:
  explicit ProjectContextFactory(std::string cobalt_registry_base64);

  std::unique_ptr<ProjectContext> NewProjectContext(
      std::string customer_name, std::string project_name,
      ReleaseStage release_stage = GA);

  std::unique_ptr<encoder::ProjectContext> NewLegacyProjectContext(
      uint32_t customer_id, uint32_t project_id);

  std::unique_ptr<ProjectContext> TakeUniqueProjectContext(
      ReleaseStage release_stage = GA);

  std::unique_ptr<encoder::ProjectContext> TaketUniqueLegacyProjectContext();

  bool is_valid() { return is_valid_; }

  bool is_single_project() { return is_single_project_; }

  bool is_single_legacy_project() { return is_single_legacy_project_; }

 private:
  bool is_valid_ = false;
  bool is_single_project_ = false;
  bool is_single_legacy_project_ = false;
  std::unique_ptr<CobaltRegistry> cobalt_registry_;
  std::unique_ptr<config::ProjectConfigs> project_configs_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_CONTEXT_FACTORY_H_
