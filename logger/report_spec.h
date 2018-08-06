// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_LOGGER_REPORT_SPEC_H_
#define COBALT_LOGGER_REPORT_SPEC_H_

#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"

namespace cobalt {
namespace logger {

class Project {
 public:
  Project(uint32_t customer_id, uint32_t project_id, std::string customer_name,
          std::string project_name);

  const std::string customer_name() const { return customer_name_; }
  uint32_t customer_id() const { return customer_id_; }
  const std::string name() const { return project_name_; }
  uint32_t id() const { return project_id_; }

  const std::string DebugString() const;

 private:
  const uint32_t customer_id_;
  const uint32_t project_id_;
  const std::string customer_name_;
  const std::string project_name_;
};

// ReportSpec is an abstract interface that gives read-only access to
// the core fields of a Cobalt ReportDefinition.
class ReportSpec {
 public:
  virtual ~ReportSpec() = default;

  virtual const Project& project() const = 0;
  virtual const std::string& metric_name() const = 0;
  virtual uint32_t metric_id() const = 0;
  virtual const std::string& report_name() const = 0;
  virtual uint32_t report_id() const = 0;

  typedef const google::protobuf::RepeatedField<int> SystemProfileFields;

  virtual const SystemProfileFields& system_profile_fields() const = 0;
};

// A BasicRapporReportSpec is a ReportSpec for a ReportDefinition that also
// contains Basic RAPPOR configuration settings.
class BasicRapporReportSpec : public ReportSpec {
 public:
  virtual ~BasicRapporReportSpec() = default;

  virtual ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level()
      const = 0;

  virtual uint32_t num_categories() const = 0;
};

// A RapporReportSpec is a ReportSpec for a ReportDefinition that also
// contains String RAPPOR configuration settings.
class RapporReportSpec : public BasicRapporReportSpec {
 public:
  virtual ~RapporReportSpec() = default;

  virtual uint32_t expected_population_size() const = 0;
  virtual uint32_t expected_string_set_size() const = 0;
};

// A ForculusReportSpec is a ReportSpec for a ReportDefinition that also
// contains Forculus configuration settings.
class ForculusReportSpec : public ReportSpec {
 public:
  virtual ~ForculusReportSpec() = default;

  virtual uint32_t threshold() const = 0;
};

// A ProtoReportSpec is a concrete implementation of ReportSpec
// backed by a MetricDefinition and a ReportDefinition.
class ProtoReportSpec : public ReportSpec {
 public:
  ProtoReportSpec(const Project* project, const MetricDefinition* metric,
                  const ReportDefinition* report);
  virtual ~ProtoReportSpec() = default;

  const Project& project() const override;
  const std::string& metric_name() const override;
  uint32_t metric_id() const override;
  const std::string& report_name() const override;
  uint32_t report_id() const override;
  const SystemProfileFields& system_profile_fields() const override;

 protected:
  const Project* project_;
  const MetricDefinition* metric_;
  const ReportDefinition* report_;
};

class ProtoBasicRapporReportSpec : public ProtoReportSpec,
                                   BasicRapporReportSpec {
 public:
  ProtoBasicRapporReportSpec(const Project* project,
                             const MetricDefinition* metric,
                             const ReportDefinition* report);
  virtual ~ProtoBasicRapporReportSpec() = default;

  ReportDefinition::LocalPrivacyNoiseLevel local_privacy_noise_level()
      const override;
  uint32_t num_categories() const override { return num_categories_; }

 private:
  uint32_t num_categories_;
};

class ProtoRapporReportSpec : public ProtoBasicRapporReportSpec,
                              RapporReportSpec {
 public:
  ProtoRapporReportSpec(const Project* project, const MetricDefinition* metric,
                        const ReportDefinition* report);
  virtual ~ProtoRapporReportSpec() = default;

  uint32_t expected_population_size() const override;
  uint32_t expected_string_set_size() const override;
};

class ProtoForculusReportSpec : public ProtoReportSpec, ForculusReportSpec {
 public:
  ProtoForculusReportSpec(const Project* project,
                          const MetricDefinition* metric,
                          const ReportDefinition* report);
  virtual ~ProtoForculusReportSpec() = default;

  virtual uint32_t threshold() const override;
};

}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_REPORT_SPEC_H_
