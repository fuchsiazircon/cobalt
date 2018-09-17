// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/googletest/googletest/include/gtest/gtest.h"

#include <string>

#include "./logging.h"
#include "tink/cleartext_keyset_handle.h"
#include "tink/hybrid_encrypt.h"
#include "tink/hybrid_encrypt_factory.h"
#include "tink/json_keyset_reader.h"
#include "tink/keyset_handle.h"
#include "tink/keyset_reader.h"
#include "util/crypto_util/base64.h"

using ::cobalt::crypto::Base64Decode;
using ::crypto::tink::CleartextKeysetHandle;
using ::crypto::tink::HybridEncrypt;
using ::crypto::tink::HybridEncryptFactory;
using ::crypto::tink::JsonKeysetReader;
using ::crypto::tink::KeysetHandle;
using ::crypto::tink::KeysetReader;

namespace cobalt {
namespace util {
namespace tink {

namespace {

// The base64 encoding of a Tink hybrid keyset in JSON format generated
// using Tinkey
// (https://g3doc.corp.google.com/third_party/tink/g3doc/TINKEY.md) with key
// template ECIES_P256_HKDF_HMAC_SHA256_AES128_GCM.
const char kTestPrivateKeyset[] =
    "ewogICAgInByaW1hcnlLZXlJZCI6IDE2NTg4NzM3MTQsCiAgICAia2V5IjogW3sKICAgIC"
    "AgIC"
    "Aia2V5RGF0YSI6IHsKICAgICAgICAgICAgInR5cGVVcmwiOiAidHlwZS5nb29nbGVhcGlz"
    "LmNv"
    "bS9nb29nbGUuY3J5cHRvLnRpbmsuRWNpZXNBZWFkSGtkZlByaXZhdGVLZXkiLAogICAgIC"
    "AgIC"
    "AgICAia2V5TWF0ZXJpYWxUeXBlIjogIkFTWU1NRVRSSUNfUFJJVkFURSIsCiAgICAgICAg"
    "ICAg"
    "ICJ2YWx1ZSI6ICJFb3dCRWtRS0JBZ0NFQU1TT2hJNENqQjBlWEJsTG1kdmIyZHNaV0Z3YV"
    "hNdV"
    "kyOXRMMmR2YjJkc1pTNWpjbmx3ZEc4dWRHbHVheTVCWlhOSFkyMUxaWGtTQWhBUUdBRVlB"
    "Um9o"
    "QUtIMVJsMFg0TUh2RjY1SWl2Zlp2UENVUzBHOXViMTVOek41Z3labXJRQ1FJaUVBK0s0L0"
    "g0UE"
    "lNZm16RjFlSTdlNkNXRXZSUmNJaThSYm5qNlk0RDMwUTR5d2FJUURtaWdwM242WTUzM3Zu"
    "NEZr"
    "MVFIYWNya0pOVnRmY2dyS095a2VSMnBSSkRBXHUwMDNkXHUwMDNkIgogICAgICAgIH0sCi"
    "AgIC"
    "AgICAgIm91dHB1dFByZWZpeFR5cGUiOiAiVElOSyIsCiAgICAgICAgImtleUlkIjogMTY1"
    "ODg3"
    "MzcxNCwKICAgICAgICAic3RhdHVzIjogIkVOQUJMRUQiCiAgICB9XQp9";

std::unique_ptr<KeysetHandle> CreateTestKeysetHandle(
    const std::string& test_keyset) {
  std::string json_keyset;
  CHECK(Base64Decode(test_keyset, &json_keyset));
  std::unique_ptr<KeysetReader> keyset_reader =
      std::move(JsonKeysetReader::New(json_keyset).ValueOrDie());
  return std::move(
      CleartextKeysetHandle::Read(std::move(keyset_reader)).ValueOrDie());
}

std::unique_ptr<HybridEncrypt> CreateEncrypterFromTestKeyset(
    const std::string& test_private_keyset) {
  std::unique_ptr<KeysetHandle> public_keyset_handle = std::move(
      (CreateTestKeysetHandle(test_private_keyset)->GetPublicKeysetHandle())
          .ValueOrDie());
  return std::move(
      HybridEncryptFactory::GetPrimitive(*public_keyset_handle).ValueOrDie());
}

}  // namespace

TEST(TinkTest, Foo) {
  auto encrypter = CreateEncrypterFromTestKeyset(kTestPrivateKeyset);
}

}  // namespace tink
}  // namespace util
}  // namespace cobalt
