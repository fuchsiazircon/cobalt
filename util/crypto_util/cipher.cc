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
#include "third_party/boringssl/src/include/openssl/bn.h"
#include "third_party/boringssl/src/include/openssl/digest.h"
#include "third_party/boringssl/src/include/openssl/ec.h"
#include "third_party/boringssl/src/include/openssl/ecdh.h"
#include "third_party/boringssl/src/include/openssl/evp.h"
#include "third_party/boringssl/src/include/openssl/hkdf.h"
#include "util/crypto_util/errors.h"
#include "util/crypto_util/random.h"

namespace cobalt {

namespace crypto {

namespace {
// Note(pseudorandom) Curve constants are defined in
// third_party/boringssl/src/include/openssl/nid.h. NID_X9_62_prime256v1
// refers to the NIST p256 curve (secp256r1 or P-256 defined in FIPS 186-4
// here http://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.186-4.pdf)
#define EC_CURVE_CONSTANT NID_X9_62_prime256v1

  const EVP_AEAD* GetAEAD() {
    // Note(rudominer) The constants KEY_SIZE and NONCE_SIZE are set based
    // on the algorithm chosen. If this algorithm changes you must also
    // change those constants accordingly.
    return EVP_aead_aes_256_gcm();
  }
  static const size_t MAX_SYMM_OBJ_SIZE  = 256 / 8;  // (g^xy) object length
}  //  namespace

class CipherContext {
 public:
  ~CipherContext() {
    EVP_AEAD_CTX_cleanup(&impl_);
  }

  bool SetKey(const byte key[SymmetricCipher::KEY_SIZE]) {
    EVP_AEAD_CTX_cleanup(&impl_);
    return EVP_AEAD_CTX_init(&impl_, GetAEAD(), key, SymmetricCipher::KEY_SIZE,
                             EVP_AEAD_DEFAULT_TAG_LENGTH, NULL);
  }

  EVP_AEAD_CTX* get() {
    return &impl_;
  }

 private:
  EVP_AEAD_CTX impl_;
};

class HybridCipherContext {
 public:
  HybridCipherContext()
      : impl_(nullptr, ::EVP_PKEY_CTX_free) {}

  EVP_PKEY_CTX* get() {
    return impl_.get();
  }

  bool set(EVP_PKEY_CTX *ctx) {
    impl_.reset(ctx);
    return (nullptr != ctx);
  }

  EVP_PKEY* get_pkey() {
    return EVP_PKEY_CTX_get0_pkey(impl_.get());
  }

 private:
  std::unique_ptr<EVP_PKEY_CTX, decltype(&::EVP_PKEY_CTX_free)> impl_;
};

// SymmetricCipher methods.

SymmetricCipher::SymmetricCipher() : context_(new CipherContext()) {}

SymmetricCipher::~SymmetricCipher() {}

bool SymmetricCipher::setKey(const byte key[KEY_SIZE]) {
  return context_->SetKey(key);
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
  int ctext_len, std::vector<byte>* ptext) {
  ptext->resize(ctext_len);
  size_t out_len;
  int rc = EVP_AEAD_CTX_open(context_->get(), ptext->data(), &out_len,
      ptext->size(), nonce, NONCE_SIZE, ctext, ctext_len, NULL, 0);
  ptext->resize(out_len);
  return rc;
}

// HybridCipher methods.

HybridCipher::HybridCipher() : context_(new HybridCipherContext()),
                               symm_cipher_(new SymmetricCipher) {}

HybridCipher::~HybridCipher() {}

bool HybridCipher::SetPublicKey(const byte public_key[PUBLIC_KEY_SIZE]) {
  std::unique_ptr<EC_KEY, decltype(&::EC_KEY_free)> eckey(
      EC_KEY_new_by_curve_name(EC_CURVE_CONSTANT), EC_KEY_free);

  std::unique_ptr<EC_POINT, decltype(&::EC_POINT_free)> ecpoint(
      EC_POINT_new(EC_KEY_get0_group(eckey.get())), EC_POINT_free);

  EVP_PKEY *pkey = EVP_PKEY_new();

  // Read bytes from public_key into ecpoint
  if (!EC_POINT_oct2point(EC_KEY_get0_group(eckey.get()), ecpoint.get(),
                          public_key, PUBLIC_KEY_SIZE, nullptr)) {
    return false;
  }

  // Setup eckey with public key from ecpoint
  if (!EC_KEY_set_public_key(eckey.get(), ecpoint.get())) return false;

  // Setup pkey with EC public key eckey
  if (!EVP_PKEY_set1_EC_KEY(pkey, eckey.get())) return false;
  if (!EVP_PKEY_assign_EC_KEY(pkey, eckey.release())) return false;

  return context_->set(EVP_PKEY_CTX_new(pkey, nullptr));
}

bool HybridCipher::SetPrivateKey(const byte private_key[PRIVATE_KEY_SIZE]) {
  EC_KEY *eckey = EC_KEY_new_by_curve_name(EC_CURVE_CONSTANT);
  EVP_PKEY *pkey = EVP_PKEY_new();

  // Read bytes from public_key into BIGNUM object
  BIGNUM *bn_private_key = BN_bin2bn(private_key, PRIVATE_KEY_SIZE, nullptr);

  if (!EC_KEY_set_private_key(eckey, bn_private_key))
    return false;

  // Setup pkey with EC public key eckey
  if (!EVP_PKEY_set1_EC_KEY(pkey, eckey))
    return false;

  return context_->set(EVP_PKEY_CTX_new(pkey, nullptr));
}

bool HybridCipher::Encrypt(const byte *ptext, int ptext_len,
                           byte public_key_part_out[PUBLIC_KEY_SIZE],
                           byte salt_out[SALT_SIZE],
                           byte nonce_out[NONCE_SIZE],
                           std::vector<byte>* ctext) {
  std::unique_ptr<EC_KEY, decltype(&::EC_KEY_free)> eckey(
      EC_KEY_new_by_curve_name(EC_CURVE_CONSTANT), EC_KEY_free);
  if (!eckey) {
    return false;
  }

  // Generate fresh EC key. The public key will be published in
  // public_key_part and the EC key will be used to generate a symmetric key
  // that encrypts ptext bytes into ctext
  if (!EC_KEY_generate_key(eckey.get()))
    return false;

  // Write EC public key into public_key_part
  if (EC_POINT_point2oct(EC_KEY_get0_group(eckey.get()),
                         EC_KEY_get0_public_key(eckey.get()),
                         POINT_CONVERSION_COMPRESSED,
                         public_key_part_out,
                         PUBLIC_KEY_SIZE, nullptr) != PUBLIC_KEY_SIZE)
    return false;

  byte shared_key[MAX_SYMM_OBJ_SIZE];  // To store g^(xy) after ECDH
  const EC_POINT *ec_pub_point =
      EC_KEY_get0_public_key(EVP_PKEY_get0_EC_KEY(context_->get_pkey()));
  size_t shared_key_len = ECDH_compute_key(shared_key, sizeof(shared_key),
                                           ec_pub_point, eckey.get(), nullptr);
  if (shared_key_len != sizeof(shared_key)) {
    return false;
  }

  // Fill salt with random bytes
  Random rand;
  rand.RandomBytes(salt_out, SALT_SIZE);

  // Derive hkdf_derived_key by running HKDF with SHA256 and random salt
  byte hkdf_derived_key[SymmetricCipher::KEY_SIZE];
  if (!HKDF(hkdf_derived_key, SymmetricCipher::KEY_SIZE, EVP_sha256(),
           shared_key, shared_key_len,
           salt_out, SALT_SIZE,
           nullptr, 0))
    return false;

  // Choose random nonce for symmetric encryption
  rand.RandomBytes(nonce_out, NONCE_SIZE);

  // Do symmetric encryption with hkdf_derived_key
  if (!symm_cipher_->setKey(hkdf_derived_key)) return false;
  if (!symm_cipher_->encrypt(nonce_out, ptext, ptext_len, ctext))
    return false;

  // EC_POINT_free(ecpoint);
  // EVP_PKEY_free(pkey2);
  // EVP_PKEY_free(pkey);

  // Success
  return true;
}

bool HybridCipher::Decrypt(const byte public_key_part[PUBLIC_KEY_SIZE],
                           const byte salt[SALT_SIZE],
                           const byte nonce[NONCE_SIZE],
                           const byte *ctext, int ctext_len,
                           std::vector<byte>* ptext) {
  byte key[MAX_SYMM_OBJ_SIZE];  // To store temp symmetric key derived
                                // from two keys
  size_t key_len;
  byte out_key[SymmetricCipher::KEY_SIZE];  // To store final HKDF-derived key

  // Read public_key_part into new EVP_PKEY object
  EC_KEY *eckey = EC_KEY_new_by_curve_name(EC_CURVE_CONSTANT);
  EC_POINT *ecpoint = EC_POINT_new(EC_KEY_get0_group(eckey));
  EVP_PKEY *pkey_from_public_key_part = EVP_PKEY_new();

  // Read bytes from public_key into ecpoint
  if (!EC_POINT_oct2point(EC_KEY_get0_group(eckey), ecpoint, public_key_part,
                          PUBLIC_KEY_SIZE, nullptr))
    return false;

  // Setup eckey with public key from ecpoint
  if (!EC_KEY_set_public_key(eckey, ecpoint))
    return false;

  // Setup pkey_from_public_key_part with EC public key eckey
  if (!EVP_PKEY_set1_EC_KEY(pkey_from_public_key_part, eckey))
    return false;

  // Derive shared key
  if (!EVP_PKEY_derive_init(context_->get())) return false;
  if (!EVP_PKEY_derive_set_peer(context_->get(), pkey_from_public_key_part))
    return false;

  // Derive shared key between pkey_from_public_key_part and key in context
  // returned by impl_->get()
  if (!EVP_PKEY_derive(context_->get(), key, &key_len)) return false;
  if (MAX_SYMM_OBJ_SIZE != key_len) return false;

  // Derive out_key by running HKDF with SHA256 and given salt
  if (!HKDF(out_key, SymmetricCipher::KEY_SIZE, EVP_sha256(),
           key, key_len,
           salt, SALT_SIZE,
           nullptr, 0))
    return false;

  // Now decrypt using symm_cipher_ interface
  if (!symm_cipher_->setKey(out_key)) return false;
  if (!symm_cipher_->decrypt(nonce, ctext, ctext_len, ptext)) return false;

  // Success
  return true;
}

}  // namespace crypto

}  // namespace cobalt

