// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_PROJECT_CONTEXT_H_
#define COBALT_LOGGER_PROJECT_CONTEXT_H_

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "config/metric_definition.pb.h"

namespace cobalt {
namespace logger {

class Project {
 public:
  Project(uint32_t customer_id, uint32_t project_id, std::string customer_name,
          std::string project_name, ReleaseStage release_stage);

  uint32_t customer_id() const { return customer_id_; }
  uint32_t project_id() const { return project_id_; }
  const std::string customer_name() const { return customer_name_; }
  const std::string project_name() const { return project_name_; }
  ReleaseStage release_stage() const { return release_stage_; }

  const std::string DebugString() const;

 private:
  const uint32_t customer_id_;
  const uint32_t project_id_;
  const std::string customer_name_;
  const std::string project_name_;

  // The stage in the release cycle that this project declares itself to be.
  const ReleaseStage release_stage_;
};

class MetricId {
 public:
  explicit MetricId(const Project* project,
                    const MetricDefinition* metric_definition);

  const Project& project() const;

  uint32_t id() const;

  const std::string& metric_name() const;

 private:
  const Project* project_;
  const MetricDefinition* metric_definition_;
};

class ProjectContext {
 public:
  ProjectContext(uint32_t customer_id, uint32_t project_id,
                 std::string customer_name, std::string project_name,
                 std::unique_ptr<MetricDefinitions> metric_definitions,
                 ReleaseStage release_stage = GA);

  const MetricDefinition* GetMetric(const std::string& metric_name) const;

  const Project& project() const { return project_; }

  const std::string DebugString() const { return project_.DebugString(); }

 private:
  Project project_;
  const std::unique_ptr<MetricDefinitions> metric_definitions_;
  std::map<const std::string, const MetricDefinition*> metrics_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_CONTEXT_H_
