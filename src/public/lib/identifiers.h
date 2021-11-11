// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_PUBLIC_LIB_IDENTIFIERS_H_
#define COBALT_SRC_PUBLIC_LIB_IDENTIFIERS_H_

#include <stdint.h>

#include <string>
#include <tuple>

#include "src/lib/util/status_builder.h"
#include "src/pb/observation_batch.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/project.pb.h"

namespace cobalt::lib {

class ProjectIdentifier;
class MetricIdentifier;
class ReportIdentifier;

class CustomerIdentifier {
 public:
  explicit CustomerIdentifier(uint32_t customer_id) : customer_id_(customer_id) {}
  virtual ~CustomerIdentifier() = default;

  // Conversion constructors
  explicit CustomerIdentifier(const Project& project) : customer_id_(project.customer_id()) {}
  explicit CustomerIdentifier(const ObservationMetadata& metadata)
      : customer_id_(metadata.customer_id()) {}
  explicit CustomerIdentifier(const MetricDefinition& metric)
      : customer_id_(metric.customer_id()) {}

  // Builder-style ProjectIdentifier constructor.
  [[nodiscard]] ProjectIdentifier WithProject(uint32_t project_id) const;

  [[nodiscard]] uint32_t customer_id() const { return customer_id_; }

  // Utility methods
  bool operator<(const CustomerIdentifier& o) const { return customer_id_ < o.customer_id_; }
  [[nodiscard]] virtual std::string ToString() const { return std::to_string(customer_id_); }

 private:
  uint32_t customer_id_;
};

class ProjectIdentifier : public CustomerIdentifier {
 public:
  ProjectIdentifier(const CustomerIdentifier& customer_id, uint32_t project_id)
      : CustomerIdentifier(customer_id), project_id_(project_id) {}
  ~ProjectIdentifier() override = default;

  // Conversion contstructors
  explicit ProjectIdentifier(const Project& project)
      : CustomerIdentifier(project), project_id_(project.project_id()) {}
  explicit ProjectIdentifier(const ObservationMetadata& metadata)
      : CustomerIdentifier(metadata), project_id_(metadata.project_id()) {}
  explicit ProjectIdentifier(const MetricDefinition& metric)
      : CustomerIdentifier(metric), project_id_(metric.project_id()) {}

  // Builder-style MetricIdentifier constructor.
  [[nodiscard]] MetricIdentifier WithMetric(uint32_t metric_id) const;

  [[nodiscard]] uint32_t project_id() const { return project_id_; }

  // Utility methods
  bool operator<(const ProjectIdentifier& o) const {
    return std::tuple(customer_id(), project_id_) < std::tuple(o.customer_id(), o.project_id_);
  }
  [[nodiscard]] std::string ToString() const override {
    return CustomerIdentifier::ToString() + "." + std::to_string(project_id_);
  }

 private:
  uint32_t project_id_;
};

class MetricIdentifier : public ProjectIdentifier {
 public:
  MetricIdentifier(const ProjectIdentifier& project_id, uint32_t metric_id)
      : ProjectIdentifier(project_id), metric_id_(metric_id) {}
  ~MetricIdentifier() override = default;

  // Conversion constructors
  explicit MetricIdentifier(const ObservationMetadata& metadata)
      : ProjectIdentifier(metadata), metric_id_(metadata.metric_id()) {}
  explicit MetricIdentifier(const MetricDefinition& metric)
      : ProjectIdentifier(metric), metric_id_(metric.id()) {}

  // Builder-style ReportIdentifier constructor.
  [[nodiscard]] ReportIdentifier WithReport(uint32_t report_id) const;

  [[nodiscard]] uint32_t metric_id() const { return metric_id_; }

  // Utility methods.
  bool operator<(const MetricIdentifier& o) const {
    return std::tuple(customer_id(), project_id(), metric_id_) <
           std::tuple(o.customer_id(), o.project_id(), o.metric_id_);
  }
  [[nodiscard]] std::string ToString() const override {
    return ProjectIdentifier::ToString() + "." + std::to_string(metric_id_);
  }

 private:
  uint32_t metric_id_;
};

class ReportIdentifier : public MetricIdentifier {
 public:
  ReportIdentifier(const MetricIdentifier& metric_id, uint32_t report_id)
      : MetricIdentifier(metric_id), report_id_(report_id) {}
  ~ReportIdentifier() override = default;

  // Conversion constructors.
  explicit ReportIdentifier(const ObservationMetadata& metadata)
      : MetricIdentifier(metadata), report_id_(metadata.report_id()) {}

  [[nodiscard]] uint32_t report_id() const { return report_id_; }

  // Utility methods.
  bool operator<(const ReportIdentifier& o) const {
    return std::tuple(customer_id(), project_id(), metric_id(), report_id_) <
           std::tuple(o.customer_id(), o.project_id(), o.metric_id(), o.report_id_);
  }
  [[nodiscard]] std::string ToString() const override {
    return MetricIdentifier::ToString() + "." + std::to_string(report_id_);
  }

 private:
  uint32_t report_id_;
};

}  // namespace cobalt::lib

namespace cobalt::util {

#define ID_FORMATTER(ty, name)                                                 \
  template <>                                                                  \
  class ContextFormatter<ty> {                                                 \
   public:                                                                     \
    explicit ContextFormatter(const ty& v) : v_(v) {}                          \
    static inline std::string default_key() { return (name); }                 \
    inline void write_value(std::ostream& stream) { stream << v_.ToString(); } \
                                                                               \
   private:                                                                    \
    const ty& v_;                                                              \
  }

ID_FORMATTER(lib::CustomerIdentifier, "Customer");
ID_FORMATTER(lib::ProjectIdentifier, "Project");
ID_FORMATTER(lib::MetricIdentifier, "Metric");
ID_FORMATTER(lib::ReportIdentifier, "Report");

}  // namespace cobalt::util

#endif  // COBALT_SRC_PUBLIC_LIB_IDENTIFIERS_H_
