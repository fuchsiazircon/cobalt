// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_PROTO_UTIL_H
#define COBALT_UTIL_PROTO_UTIL_H

#include <google/protobuf/message.h>

#include "./logging.h"
#include "util/crypto_util/base64.h"

namespace cobalt {
namespace util {

// Given a proto message, populates a string with the base64 encoding of the
// serialized message and returns |true| on success. Logs an error and returns
// |false| if either serialization or base64-encoding fails.
bool SerializeToBase64(const ::google::protobuf::MessageLite& message,
                       std::string* encoded_message);

// Given the base64 encoding of a serialized proto message, recovers the
// message and returns |true| on success. Logs an error and returns |false| if
// either base64-decoding or deserialization fails.
bool DeserializeFromBase64(const std::string& encoded_message,
                           ::google::protobuf::MessageLite* message);

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_PROTO_UTIL_H_
