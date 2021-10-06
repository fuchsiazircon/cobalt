// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_

#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::util {

// ContextExtractor is used for types that cannot (for whatever reason) implement
// StatusBuilder::ContextProvider.
template <typename T, typename B>
class ContextExtractor {
 public:
  virtual void ExtractContext(B& builder) = 0;
};

template <typename B>
class ContextExtractor<ReportDefinition, B> {
 public:
  explicit ContextExtractor(const ReportDefinition& v) : v_(v) {}
  void ExtractContext(B& builder) { builder.WithContext("Report", v_.report_name()); }

 private:
  const ReportDefinition& v_;
};

template <typename B>
class ContextExtractor<MetricDefinition, B> {
 public:
  explicit ContextExtractor(const MetricDefinition& v) : v_(v) {}
  void ExtractContext(B& builder) { builder.WithContext("Metric", v_.metric_name()); }

 private:
  const MetricDefinition& v_;
};

#define PB_ENUM_EXTRACTOR(ty)                                                    \
  template <typename B>                                                          \
  class ContextExtractor<ty, B> {                                                \
   public:                                                                       \
    explicit ContextExtractor(const ty& v) : v_(v) {}                            \
    void ExtractContext(B& builder) { builder.WithContext(#ty, ty##_Name(v_)); } \
                                                                                 \
   private:                                                                      \
    const ty& v_;                                                                \
  }

PB_ENUM_EXTRACTOR(MetricDefinition::MetricType);
PB_ENUM_EXTRACTOR(ReportDefinition::ReportType);
PB_ENUM_EXTRACTOR(ReportDefinition::OnDeviceAggregationType);

#undef BASIC_EXTRACTOR

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
