// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_PROTO_STORE_PROTO_STORE_H_
#define COBALT_PROTO_STORE_PROTO_STORE_H_

#include <string>

namespace cobalt {
namespace proto_store {

template <class Proto>
class ProtoStore {
 public:
  ProtoStore(std::string cache_file) : cache_file_(cache_file){};

 private:
  const std::string cache_file_;
};

}  // namespace proto_store
}  // namespace cobalt

#endif  // COBALT_PROTO_STORE_PROTO_STORE_H_
