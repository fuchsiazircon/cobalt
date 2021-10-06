// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_IMPL_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_IMPL_H_

#include "src/lib/util/status_builder.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::util {

template <>
class ContextFormatter<ReportDefinition> {
 public:
  explicit ContextFormatter(const ReportDefinition& v) : v_(v) {}
  inline static std::string default_key() { return "Report"; }
  inline void write_value(std::ostream& stream) { stream << v_.report_name(); }

 private:
  const ReportDefinition& v_;
};

template <>
class ContextFormatter<MetricDefinition> {
 public:
  explicit ContextFormatter(const MetricDefinition& v) : v_(v) {}
  inline static std::string default_key() { return "Metric"; }
  inline void write_value(std::ostream& stream) { stream << v_.metric_name(); }

 private:
  const MetricDefinition& v_;
};

#define PB_ENUM_FORMATTER(ty)                                                  \
  template <>                                                                  \
  class ContextFormatter<ty> {                                                 \
   public:                                                                     \
    explicit ContextFormatter(const ty& v) : v_(v) {}                          \
    inline static std::string default_key() { return #ty; }                    \
    inline void write_value(std::ostream& stream) { stream << ty##_Name(v_); } \
                                                                               \
   private:                                                                    \
    const ty& v_;                                                              \
  }

PB_ENUM_FORMATTER(ReportDefinition::OnDeviceAggregationType);
PB_ENUM_FORMATTER(ReportDefinition::ReportType);

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_IMPL_H_
