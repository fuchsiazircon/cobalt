// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ENCODER_SYSTEM_DATA_H_
#define COBALT_ENCODER_SYSTEM_DATA_H_

#include "./observation.pb.h"

namespace cobalt {
namespace encoder {

class SystemDataInterface {
 public:
  // Returns the SystemProfile for the current system.
  virtual const SystemProfile& system_profile() const = 0;
};

class SystemData : public SystemDataInterface {
 public:
  // Constructor: Populuates system_profile_ with the real SystemProfile
  // of the actual running system.
  SystemData();

  // Returns the SystemProfile for the current system.
  const SystemProfile& system_profile() const override {
    return system_profile_;
  }

 private:
  void PopulateSystemProfile();

  SystemProfile system_profile_;
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_SYSTEM_DATA_H_
