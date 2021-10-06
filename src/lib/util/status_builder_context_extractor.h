// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_

#include "src/pb/event.pb.h"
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

template <typename V>
class StatusValueFormatter {
  virtual void write(std::ostream& stream) = 0;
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

template <>
class StatusValueFormatter<Event::TypeCase> {
 public:
  explicit StatusValueFormatter(const Event::TypeCase& v) : v_(v) {}
  std::string v() {
    switch (v_) {
      case Event::kEventOccurredEvent:
        return "EVENT_OCCURRED";
      case Event::kEventCountEvent:
        return "EVENT_COUNT";
      case Event::kElapsedTimeEvent:
        return "ELAPSED_TIME";
      case Event::kFrameRateEvent:
        return "FRAME_RATE";
      case Event::kMemoryUsageEvent:
        return "MEMORY_USAGE";
      case Event::kIntHistogramEvent:
        return "INT_HISTOGRAM";
      case Event::kOccurrenceEvent:
        return "OCCURRENCE";
      case Event::kIntegerEvent:
        return "INTEGER";
      case Event::kIntegerHistogramEvent:
        return "INTEGER_HISTOGRAM";
      case Event::kStringEvent:
        return "STRING";
      case Event::kCustomEvent:
        return "CUSTOM";
      default:
        return "UNKNOWN_CASE";
    }
  }
  void write(std::ostream& stream) { stream << v(); }

 private:
  const Event::TypeCase& v_;
};

template <typename B>
class ContextExtractor<Event::TypeCase, B> {
 public:
  explicit ContextExtractor(const Event::TypeCase& v) : v_(v) {}
  void ExtractContext(B& builder) { builder.WithContext("Event::TypeCase", v_); }

 private:
  const Event::TypeCase& v_;
};

#define PB_ENUM_EXTRACTOR_AND_FORMATTER(ty)                           \
  template <>                                                         \
  class StatusValueFormatter<ty> {                                    \
   public:                                                            \
    explicit StatusValueFormatter(const ty& v) : v_(v) {}             \
    void write(std::ostream& stream) { stream << ty##_Name(v_); }     \
                                                                      \
   private:                                                           \
    const ty& v_;                                                     \
  };                                                                  \
                                                                      \
  template <typename B>                                               \
  class ContextExtractor<ty, B> {                                     \
   public:                                                            \
    explicit ContextExtractor(const ty& v) : v_(v) {}                 \
    void ExtractContext(B& builder) { builder.WithContext(#ty, v_); } \
                                                                      \
   private:                                                           \
    const ty& v_;                                                     \
  }

PB_ENUM_EXTRACTOR_AND_FORMATTER(MetricDefinition::MetricType);
PB_ENUM_EXTRACTOR_AND_FORMATTER(ReportDefinition::ReportType);
PB_ENUM_EXTRACTOR_AND_FORMATTER(ReportDefinition::OnDeviceAggregationType);

#undef PB_ENUM_EXTRACTOR

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
