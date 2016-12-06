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

#include <memory>
#include <vector>

#include "third_party/boringssl/src/include/openssl/aead.h"
#include "third_party/boringssl/src/include/openssl/bn.h"
#include "third_party/boringssl/src/include/openssl/digest.h"
#include "third_party/boringssl/src/include/openssl/ec.h"
#include "third_party/boringssl/src/include/openssl/evp.h"
#include "third_party/boringssl/src/include/openssl/hkdf.h"
#include "util/crypto_util/cipher.h"
#include "util/crypto_util/errors.h"
#include "util/crypto_util/random.h"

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
  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  EC_POINT *ecpoint = EC_POINT_new(EC_KEY_get0_group(eckey));
  EVP_PKEY *pkey = EVP_PKEY_new();

  // Read bytes from public_key into ecpoint
  if (!EC_POINT_oct2point(EC_KEY_get0_group(eckey), ecpoint,
                         public_key, PUBLIC_KEY_SIZE, nullptr))
    return false;

  // Setup eckey with public key from ecpoint
  if (!EC_KEY_set_public_key(eckey, ecpoint))
    return false;

  // Setup pkey with EC public key eckey
  if (!EVP_PKEY_set1_EC_KEY(pkey, eckey))
    return false;

  return context_->set(EVP_PKEY_CTX_new(pkey, nullptr));
}

bool HybridCipher::SetPrivateKey(const byte private_key[PRIVATE_KEY_SIZE]) {
  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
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

bool HybridCipher::encrypt(const byte *ptext, int ptext_len,
                           std::vector<byte>* public_key_part,
                           std::vector<byte>* salt,
                           std::vector<byte>* nonce,
                           std::vector<byte>* ctext) {
  Random rand;
  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  byte key[MAX_SYMM_OBJ_SIZE];  // To store temp symmetric key derived
                                // from the two public keys
  size_t key_len;
  byte out_key[SYMM_KEY_SIZE];  // To store final HKDF-derived key

  // Generate fresh EC key. The public key will be published in
  // public_key_part and the EC key will be used to generate a symmetric key
  // that encrypts ptext bytes into ctext
  if (!EC_KEY_generate_key(eckey))
    return false;
  EC_POINT *ecpoint = EC_POINT_dup(EC_KEY_get0_public_key(eckey),
                                   EC_KEY_get0_group(eckey));

  // Write EC public key into public_key_part
  public_key_part->resize(PUBLIC_KEY_SIZE);
  if (EC_POINT_point2oct(EC_KEY_get0_group(eckey), ecpoint,
                        POINT_CONVERSION_COMPRESSED,
                        public_key_part->data(),
                        PUBLIC_KEY_SIZE, nullptr) != PUBLIC_KEY_SIZE)
    return false;

  // Generate PKEY object and corresponding PKEY_CTX with EC key
  EVP_PKEY *pkey2 = EVP_PKEY_new();
  if (!EVP_PKEY_set1_EC_KEY(pkey2, eckey)) return false;
  EVP_PKEY_CTX* pkey2_ctx = EVP_PKEY_CTX_new(pkey2, nullptr);

  // Populate another PKEY object with private key from context_
  EVP_PKEY *pkey = EVP_PKEY_new();
  pkey = context_->get_pkey();

  // Use PKEY_CTX object to do key derivation
  if (!EVP_PKEY_derive_init(pkey2_ctx)) return false;
  if (!EVP_PKEY_derive_set_peer(pkey2_ctx, pkey)) return false;
  if (!EVP_PKEY_derive(pkey2_ctx, key, &key_len)) return false;
  if (MAX_SYMM_OBJ_SIZE != key_len) return false;

  // Fill salt with random bytes
  salt->resize(SALT_SIZE);
  rand.RandomBytes(salt->data(), salt->size());

  // Derive out_key by running HKDF with SHA256 and random salt
  if (!HKDF(out_key, SYMM_KEY_SIZE, EVP_sha256(),
           key, key_len,
           salt->data(), salt->size(),
           nullptr, 0))
    return false;

  // Choose random nonce for symmetric encryption
  rand.RandomBytes(nonce->data(), NONCE_SIZE);

  // Do symmetric encryption with out_key
  if (!symm_cipher_->setKey(out_key)) return false;
  if (!symm_cipher_->encrypt(nonce->data(), ptext, ptext_len, ctext))
    return false;

  EC_POINT_free(ecpoint);
  EVP_PKEY_free(pkey2);
  EVP_PKEY_free(pkey);

  // Success
  return true;
}

bool HybridCipher::decrypt(const byte *public_key_part,
                           int public_key_part_len,
                           const byte *salt, int salt_len,
                           const byte nonce[SymmetricCipher::NONCE_SIZE],
                           const byte *ctext, int ctext_len,
                           std::vector<byte>* ptext) {
  byte key[MAX_SYMM_OBJ_SIZE];  // To store temp symmetric key derived
                                // from two keys
  size_t key_len;
  byte out_key[SYMM_KEY_SIZE];  // To store final HKDF-derived key

  // Read public_key_part into new EVP_PKEY object
  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  EC_POINT *ecpoint = EC_POINT_new(EC_KEY_get0_group(eckey));
  EVP_PKEY *pkey_from_public_key_part = EVP_PKEY_new();

  // Read bytes from public_key into ecpoint
  if (!EC_POINT_oct2point(EC_KEY_get0_group(eckey), ecpoint, public_key_part,
                         public_key_part_len, nullptr))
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
  if (!HKDF(out_key, SYMM_KEY_SIZE, EVP_sha256(),
           key, key_len,
           salt, salt_len,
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

