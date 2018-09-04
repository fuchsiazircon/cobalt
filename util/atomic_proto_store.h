// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_ATOMIC_PROTO_STORE_H_
#define COBALT_UTIL_ATOMIC_PROTO_STORE_H_

#include <string>

#include "third_party/tensorflow_statusor/statusor.h"
#include "util/status.h"

namespace cobalt {
namespace util {

template <class Proto>
class AtomicProtoStore {
 public:
  AtomicProtoStore(std::string filename) : filename_(filename){};

  Status Write(Proto proto) {
    std::string;
    proto.SerializeToString(
  }
  StatusOr<Proto> Read();

 private:
  const std::string filename_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_ATOMIC_PROTO_STORE_H_
