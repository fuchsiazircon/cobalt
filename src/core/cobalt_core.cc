// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/core/cobalt_core.h"

#include "src/observation_store/observation_store.h"

namespace cobalt::core {

CobaltCore::CobaltCore(system_data::SystemData::Config system_data,
                       observation_store::ObservationStore::Config observation_store,
                       uploader::UploadScheduler::Config upload_scheduler)
    : system_data_(std::move(system_data)) {}

}  // namespace cobalt::core
