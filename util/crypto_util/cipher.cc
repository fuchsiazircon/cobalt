// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "util/crypto_util/cipher.h"

#include <memory>
#include <vector>

#include "third_party/boringssl/src/include/openssl/aead.h"
#include "third_party/boringssl/src/include/openssl/digest.h"
#include "third_party/boringssl/src/include/openssl/ec.h"
#include "third_party/boringssl/src/include/openssl/evp.h"
#include "third_party/boringssl/src/include/openssl/hkdf.h"
#include "third_party/boringssl/src/include/openssl/rand.h"

namespace cobalt {

namespace crypto {

namespace {
  const EVP_AEAD* GetAEAD() {
    // Note(rudominer) The constants KEY_SIZE and NONCE_SIZE are set based
    // on the algorithm chosen. If this algorithm changes you must also
    // change those constants accordingly.
    return EVP_aead_aes_256_gcm();
  }
}  //  namespace

class CipherContext {
 public:
  CipherContext()
      : impl_(new EVP_AEAD_CTX(), ::EVP_AEAD_CTX_cleanup) {}

  EVP_AEAD_CTX* get() {
    return impl_.get();
  }

 private:
  std::unique_ptr<EVP_AEAD_CTX, decltype(&::EVP_AEAD_CTX_cleanup)> impl_;
};

class PublicCipherContext {
 public:
  PublicCipherContext()
      : impl_(EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr),
              ::EVP_PKEY_CTX_free) {}

  EVP_PKEY_CTX* get() {
    return impl_.get();
  }

  void set(EVP_PKEY_CTX *ctx) {
    impl_ = std::make_unique<EVP_PKEY_CTX>(ctx);
  }

 private:
  std::unique_ptr<EVP_PKEY_CTX, decltype(&::EVP_PKEY_CTX_free)> impl_;
};

// SymmetricCipher methods.

SymmetricCipher::SymmetricCipher() : context_(new CipherContext()) {}

SymmetricCipher::~SymmetricCipher() {}

bool SymmetricCipher::setKey(const byte key[KEY_SIZE]) {
  return EVP_AEAD_CTX_init(context_->get(), GetAEAD(), key,
                           KEY_SIZE, EVP_AEAD_DEFAULT_TAG_LENGTH, NULL);
}

bool SymmetricCipher::encrypt(const byte nonce[NONCE_SIZE], const byte *ptext,
    int ptext_len, std::vector<byte>* ctext) {

  int max_out_len = EVP_AEAD_max_overhead(GetAEAD()) + ptext_len;
  ctext->resize(max_out_len);
  size_t out_len;
  int rc = EVP_AEAD_CTX_seal(context_->get(), ctext->data(), &out_len,
      max_out_len, nonce, NONCE_SIZE, ptext, ptext_len, NULL, 0);
  ctext->resize(out_len);
  return rc;
}

bool SymmetricCipher::decrypt(const byte nonce[NONCE_SIZE], const byte *ctext,
  int ctext_len, std::vector<byte>* rtext) {
  rtext->resize(ctext_len);
  size_t out_len;
  int rc = EVP_AEAD_CTX_open(context_->get(), rtext->data(), &out_len,
      rtext->size(), nonce, NONCE_SIZE, ctext, ctext_len, NULL, 0);
  rtext->resize(out_len);
  return rc;
}

// PublicCipher methods.

PublicCipher::PublicCipher() : context_(new PublicCipherContext())  {}

PublicCipher::~PublicCipher() {}

bool PublicCipher::setPublicKey(const byte public_key[PUBLIC_KEY_SIZE]) {
  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  EC_POINT *ecpoint = EC_POINT_new(EC_KEY_get0_group(eckey));
  EVP_PKEY *pkey = EVP_PKEY_new();

  // Read bytes from public_key into ecpoint
  if(!EC_POINT_oct2point(EC_KEY_get0_group(eckey), ecpoint,
                         public_key, PUBLIC_KEY_SIZE, nullptr))
    return 0;

  // Setup eckey with public key from ecpoint
  if(!EC_KEY_set_public_key(eckey, ecpoint))
    return 0;

  // Setup pkey with EC public key eckey
  if(!EVP_PKEY_set1_EC_KEY(pkey, eckey))
    return 0;

  context_->set(EVP_PKEY_CTX_new(pkey, nullptr));
}

}  // namespace crypto

}  // namespace cobalt

