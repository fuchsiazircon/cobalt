// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/project_context.h"

#include <sstream>

#include "./logging.h"

namespace cobalt {
namespace logger {

namespace {

void PopulateProject(uint32_t customer_id, uint32_t project_id,
                     std::string customer_name, std::string project_name,
                     ReleaseStage release_stage, Project* project) {
  project->set_customer_id(customer_id);
  project->set_project_id(project_id);
  project->set_customer_name(std::move(customer_name));
  project->set_project_name(std::move(project_name));
  project->set_release_stage(release_stage);
}

std::string MakeAggregationKey(const MetricDefinition* metric,
                               const ReportDefinition* report) {
  LocalAggregationKey key_data;
  key_data.set_customer_id(metric->customer_id());
  key_data.set_project_id(metric->project_id());
  key_data.set_metric_id(metric->id());
  key_data.set_report_id(report->id());

  std::string key;
  key_data.SerializeToString(&key);
  return key;
}

AggregationConfig MakeAggregationConfig(const std::string& serialized_project,
                                        const std::string& serialized_metric,
                                        const ReportDefinition* report) {
  AggregationConfig config;
  config.set_project(serialized_project);
  config.set_metric(serialized_metric);
  report->SerializeToString(config.mutable_report());
  for (const auto& window_size : report->window_size()) {
    config.add_window_size(window_size);
  }
  return config;
}

}  // namespace

std::string MetricDebugString(const MetricDefinition& metric) {
  std::ostringstream stream;
  stream << metric.metric_name() << " (" << metric.id() << ")";
  return stream.str();
}

MetricRef::MetricRef(const Project* project,
                     const MetricDefinition* metric_definition)
    : project_(project), metric_definition_(metric_definition) {}

const Project& MetricRef::project() const { return *project_; }

uint32_t MetricRef::metric_id() const { return metric_definition_->id(); }

const std::string& MetricRef::metric_name() const {
  return metric_definition_->metric_name();
}

ProjectContext::ProjectContext(
    uint32_t customer_id, uint32_t project_id, std::string customer_name,
    std::string project_name,
    std::unique_ptr<MetricDefinitions> metric_definitions,
    ReleaseStage release_stage)
    : metric_definitions_(std::move(metric_definitions)) {
  CHECK(metric_definitions_);
  PopulateProject(customer_id, project_id, std::move(customer_name),
                  std::move(project_name), release_stage, &project_);
  std::string serialized_project;
  project_.SerializeToString(&serialized_project);
  // A temporary map to store serializations of metric definitions which have a
  // locally aggregated report.
  std::map<const uint32_t, std::string> serialized_metrics;
  for (const auto& metric : metric_definitions_->metric()) {
    if (metric.customer_id() == project_.customer_id() &&
        metric.project_id() == project_.project_id()) {
      metrics_by_name_[metric.metric_name()] = &metric;
      metrics_by_id_[metric.id()] = &metric;
      // If the MetricType of |metric| can be used with a locally aggregated
      // ReportType, check to see if |metric| has any locally aggregated
      // reports. If so, form and store a LocalAggregationKey and
      // AggregationConfig for that report.
      switch (metric.metric_type()) {
        case MetricDefinition::EVENT_OCCURRED: {
          for (const auto& report : metric.reports()) {
            switch (report.report_type()) {
              case ReportDefinition::UNIQUE_N_DAY_ACTIVES: {
                aggregation_keys_[metric.id()][report.id()] =
                    MakeAggregationKey(&metric, &report);
                auto iter = serialized_metrics.find(metric.id());
                if (iter == serialized_metrics.end()) {
                  std::string serialized_metric;
                  metric.SerializeToString(&serialized_metric);
                  serialized_metrics[metric.id()] = serialized_metric;
                }
                aggregation_configs_[aggregation_keys_[metric.id()]
                                                      [report.id()]] =
                    MakeAggregationConfig(serialized_project,
                                          serialized_metrics[metric.id()],
                                          &report);
              }
              default:
                continue;
            }
          }
        }
        default:
          continue;
      }
    } else {
      LOG(ERROR) << "ProjectContext constructor found a MetricDefinition "
                    "for the wrong project. Expected customer "
                 << project_.customer_name()
                 << " (id=" << project_.customer_id() << "), project "
                 << project_.project_name() << " (id=" << project_.project_id()
                 << "). Found customer_id=" << metric.customer_id()
                 << " project_id=" << metric.project_id();
    }
  }
}

const MetricDefinition* ProjectContext::GetMetric(
    const uint32_t metric_id) const {
  auto iter = metrics_by_id_.find(metric_id);
  if (iter == metrics_by_id_.end()) {
    return nullptr;
  }
  return iter->second;
}

const MetricDefinition* ProjectContext::GetMetric(
    const std::string& metric_name) const {
  auto iter = metrics_by_name_.find(metric_name);
  if (iter == metrics_by_name_.end()) {
    return nullptr;
  }
  return iter->second;
}

const std::string* ProjectContext::GetLocalAggregationKey(
    const uint32_t metric_id, const uint32_t report_id) {
  auto metric_iter = aggregation_keys_.find(metric_id);
  if (metric_iter == aggregation_keys_.end()) {
    return nullptr;
  } else {
    auto report_iter = aggregation_keys_[metric_id].find(report_id);
    if (report_iter == aggregation_keys_[metric_id].end()) {
      return nullptr;
    }
    return &(report_iter->second);
  }
}

const AggregationConfig* ProjectContext::GetAggregationConfig(
    const uint32_t metric_id, const uint32_t report_id) {
  auto key = GetLocalAggregationKey(metric_id, report_id);
  if (key == nullptr) {
    return nullptr;
  } else {
    auto iter = aggregation_configs_.find(*key);
    if (iter == aggregation_configs_.end()) {
      // Indicates that, for some report, a LocalAggregationKey exists
      // without an AggregationConfig.
      LOG(ERROR) << "This ProjectContext's AggregationConfigs are incomplete "
                    "or corrupted.";
      return nullptr;
    } else {
      return &(iter->second);
    }
  }
}

const MetricRef ProjectContext::RefMetric(
    const MetricDefinition* metric_definition) const {
  return MetricRef(&project_, metric_definition);
}

}  // namespace logger
}  // namespace cobalt
