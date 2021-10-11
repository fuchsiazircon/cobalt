// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_RANDOM_STRONG_TYPES_H_
#define COBALT_SRC_ALGORITHMS_RANDOM_STRONG_TYPES_H_

#include "src/lib/util/named_type.h"

namespace cobalt {

using PValue = util::NamedType<double, struct PValueTag>;

}

#endif  // COBALT_SRC_ALGORITHMS_RANDOM_STRONG_TYPES_H_
