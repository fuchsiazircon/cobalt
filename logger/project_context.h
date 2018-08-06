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
#include "config/report_definition.pb.h"
#include "logger/report_spec.h"

namespace cobalt {
namespace logger {

class ProjectContext {
 public:
  ProjectContext(uint32_t customer_id, uint32_t project_id,
                 std::string customer_name, std::string project_name,
                 std::unique_ptr<MetricDefinitions> metric_definitions);

  const Project& project() const { return project_; }
  const MetricDefinition* GetMetric(const std::string& metric_name) const;
  const ReportSpec* GetReport(uint32_t metric_id,
                              const std::string report_name) const;
  std::string DebugString() const { return project_.DebugString(); }

 private:
  Project project_;
  const std::unique_ptr<MetricDefinitions> metric_definitions_;
  std::map<const std::string, const MetricDefinition*> metrics_;
  std::map<const std::pair<int64_t, std::string>,
           const std::unique_ptr<ReportSpec>>
      reports_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_CONTEXT_H_
