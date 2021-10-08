// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_
#define COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_

#include <cstdint>

#include "src/lib/util/named_type.h"

namespace cobalt {

using CustomerId = util::NamedType<uint32_t, struct CustomerIdTag>;
using CustomerName = util::NamedType<std::string, struct CustomerNameTag>;
using ProjectId = util::NamedType<uint32_t, struct ProjectIdTag>;
using ProjectName = util::NamedType<std::string, struct ProjectNameTag>;
using MetricId = util::NamedType<uint32_t, struct MetricIdTag>;

}  // namespace cobalt

#endif  // COBALT_SRC_LIB_CLIENT_CPP_STRONG_TYPES_H_
