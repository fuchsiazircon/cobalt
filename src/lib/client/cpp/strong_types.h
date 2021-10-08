// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_
#define COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_

#include <cstdint>

#include "src/lib/util/named_type.h"
#include "src/lib/util/status_builder.h"

namespace cobalt {

using CustomerId = util::NamedType<uint32_t, struct CustomerIdTag>;
using ProjectId = util::NamedType<uint32_t, struct ProjectIdTag>;
using MetricId = util::NamedType<uint32_t, struct MetricIdTag>;
using ReportId = util::NamedType<uint32_t, struct ReportIdTag>;

namespace util {

#define ID_FORMATTER(ty)                                                  \
  template <>                                                             \
  class ContextFormatter<ty> {                                            \
   public:                                                                \
    explicit ContextFormatter(const ty& v) : v_(v) {}                     \
    inline static std::string default_key() { return #ty; }               \
    inline void write_value(std::ostream& stream) { stream << v_.get(); } \
                                                                          \
   private:                                                               \
    const ty& v_;                                                         \
  }

ID_FORMATTER(CustomerId);
ID_FORMATTER(ProjectId);
ID_FORMATTER(MetricId);
ID_FORMATTER(ReportId);

#undef ID_FORMATTER

}  // namespace util

}  // namespace cobalt

#endif  // COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_
