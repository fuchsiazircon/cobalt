// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_ALGORITHMS_PRIVACY_RANDOMIZED_ROUND_H_
#define COBALT_SRC_ALGORITHMS_PRIVACY_RANDOMIZED_ROUND_H_

#include "src/algorithms/random/random.h"

namespace cobalt {

uint64_t IntegerToIndex(int64_t value, int64_t min_value, int64_t max_value,
                        uint64_t num_index_points,
                        BitGeneratorInterface<uint32_t>* gen);

uint64_t DoubleToIndex(double value, double min_value, double max_value,
                       uint64_t num_index_points,
                       BitGeneratorInterface<uint32_t>* gen);

int64_t IntegerFromIndex(uint64_t index, int64_t min_value, int64_t max_value,
                         uint64_t num_index_points);

double DoubleFromIndex(uint64_t index, double min_value, double max_value,
                       uint64_t num_index_points);

}  // namespace cobalt

#endif  //  COBALT_SRC_ALGORITHMS_PRIVACY_RANDOMIZED_ROUND_H_
