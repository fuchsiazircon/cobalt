// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregate_storage.h"

namespace cobalt::local_aggregation {

LocalAggregateStorage::LocalAggregateStorage(const std::string &base_directory,
                                             util::FileSystem *fs)
    : base_directory_(base_directory), fs_(fs) {}

}  // namespace cobalt::local_aggregation
