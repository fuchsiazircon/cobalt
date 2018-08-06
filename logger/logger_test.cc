// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>
#include <utility>

#include "./gtest.h"
#include "./observation.pb.h"
#include "encoder/encoder.h"
#include "encoder/observation_store.h"
#include "encoder/shipping_manager.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStore;
using encoder::ShippingManager;
using encoder::SystemDataInterface;
using event_store::EventStore;
using util::EncryptedMessageMaker;

namespace logger {

class LoggerTest : public ::testing::Test {
 protected:
  std::unique_ptr<EventStore> event_store_;
  std::unique_ptr<ObservationStore> observation_store_;
  std::unique_ptr<ShippingManager> shipping_manager_;
  std::unique_ptr<EncryptedMessageMaker> observation_encrypter_;
  std::unique_ptr<ProjectProfile> project_profile_;
  std::unique_ptr<SystemDataInterface> system_data_;
};

TEST_F(LoggerTest, TestFoo) {
  Logger logger(ClientSecret::GenerateNewSecret(), event_store_.get(),
                observation_store_.get(), shipping_manager_.get(),
                observation_encrypter_.get(), project_profile_.get(),
                system_data_.get());
}

}  // namespace logger
}  // namespace cobalt
