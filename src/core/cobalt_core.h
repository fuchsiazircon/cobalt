// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_CORE_COBALT_CORE_H_
#define COBALT_SRC_CORE_COBALT_CORE_H_

#include "src/observation_store/observation_store.h"
#include "src/system_data/configuration_data.h"
#include "src/system_data/system_data.h"
#include "src/uploader/upload_scheduler.h"

namespace cobalt::core {

class CobaltCore {
  CobaltCore(system_data::SystemData::Config system_data,
             observation_store::ObservationStore::Config observation_store,
             uploader::UploadScheduler::Config upload_scheduler);

 private:
  system_data::SystemData system_data_;
  system_data::ConfigurationData configuration_data_;
};

}  // namespace cobalt::core

#endif
