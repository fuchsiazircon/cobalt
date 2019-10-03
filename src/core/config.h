// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_CORE_CONFIG_H_
#define COBALT_SRC_CORE_CONFIG_H_

#include <chrono>
#include <string>

#include "src/observation_store/observation_store.h"
#include "src/registry/metric_definition.pb.h"
#include "src/system_data/system_data.h"
#include "src/uploader/upload_scheduler.h"

namespace cobalt::logger {

struct CobaltConfig {
  system_data::SystemData::Config system_data;
  observation_store::ObservationStore::Config observation_store;
  uploader::UploadScheduler::Config uploader;
};

}  // namespace cobalt::logger

#endif  // COBALT_SRC_CORE_CONFIG_H_
