// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file

#ifndef COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
#define COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_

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

#undef EXTRACTOR

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_STATUS_BUILDER_CONTEXT_EXTRACTOR_H_
