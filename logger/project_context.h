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

namespace cobalt {
namespace logger {

class ProjectId {
 public:
  ProjectId(uint32_t customer_id, uint32_t project_id,
            std::string customer_name, std::string project_name);

  uint32_t customer_id() const { return customer_id_; }
  uint32_t project_id() const { return project_id_; }
  const std::string customer_name() const { return customer_name_; }
  const std::string project_name() const { return project_name_; }

  const std::string DebugString() const;

 private:
  const uint32_t customer_id_;
  const uint32_t project_id_;
  const std::string customer_name_;
  const std::string project_name_;
};

class MetricId {
 public:
  MetricId(uint32_t metric_id, std::string metric_name);
  MetricId(const MetricDefinition& metric_definition);

  uint32_t id() const { return metric_id_; }
  const std::string name() const { return metric_name_; }

 private:
  const uint32_t metric_id_;
  const std::string metric_name_;
};

class ReportId {
 public:
  ReportId(uint32_t report_id, std::string report_name);
  ReportId(const ReportDefinition& report_definition);

  uint32_t id() const { return report_id_; }
  const std::string name() const { return report_name_; }

 private:
  const uint32_t report_id_;
  const std::string report_name_;
};

struct BasicRapporSpec {
  BasicRapporSpec(
      uint32_t num_categories,
      ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level)
      : num_categories(num_categories),
        local_privacy_noise_level(local_privacy_noise_level) {}

  uint32_t num_categories;
  ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level;
};

struct RapporSpec {
  RapporSpec(uint32_t expected_population_size,
             uint32_t expected_string_set_size,
             ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level)
      : expected_population_size(expected_population_size),
        expected_string_set_size(expected_string_set_size),
        local_privacy_noise_level(local_privacy_noise_level) {}

  uint32_t expected_population_size;
  uint32_t expected_string_set_size;
  ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level;
};

struct ForculusSpec {
  ForculusSpec(uint32_t threshold) : threshold(threshold) {}
  uint32_t threshold;
};

class ProjectContext {
 public:
  ProjectContext(uint32_t customer_id, uint32_t project_id,
                 std::string customer_name, std::string project_name,
                 std::unique_ptr<MetricDefinitions> metric_definitions);

  const MetricDefinition* GetMetric(const std::string& metric_name) const;

  const ProjectId& project() const { return project_; }
  const std::string DebugString() const { return project_.DebugString(); }

 private:
  ProjectId project_;
  const std::unique_ptr<MetricDefinitions> metric_definitions_;
  std::map<const std::string, const MetricDefinition*> metrics_;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_PROJECT_CONTEXT_H_
