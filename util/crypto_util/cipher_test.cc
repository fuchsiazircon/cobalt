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
#include "util/crypto_util/errors.h"

// Includes for public-key crypto
#include "third_party/boringssl/src/include/openssl/aead.h"
#include "third_party/boringssl/src/include/openssl/bio.h"
#include "third_party/boringssl/src/include/openssl/bn.h"
#include "third_party/boringssl/src/include/openssl/digest.h"
#include "third_party/boringssl/src/include/openssl/ec.h"
#include "third_party/boringssl/src/include/openssl/evp.h"
#include "third_party/boringssl/src/include/openssl/hkdf.h"
#include "third_party/boringssl/src/include/openssl/rand.h"
#include "third_party/boringssl/src/include/openssl/rsa.h"

// End of includes for public-key crypto

#include <limits.h>
#include <string>
#include <vector>

#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "util/crypto_util/errors.h"
#include "util/crypto_util/random.h"
#include "util/crypto_util/types.h"

namespace cobalt {
namespace crypto {

const char* kLine1 = "The woods are lovely, dark and deep,\n";
const char* kLine2 = "But I have promises to keep,\n";
const char* kLine3 = "And miles to go before I sleep,\n";
const char* kLine4 = "And miles to go before I sleep.";
const char* kLines[] = {kLine1, kLine2, kLine3, kLine4};
const int kNumLines = 4;

// Tests SymmetricCipher().

// This function is invoked by the SymmetricCipherTest.
// It encrypts and then decrypts |plain_text| and checks that the
// recovered text is equal to the plain text. It generates a random
// key and nonce.
void doSymmetricCipherTest(SymmetricCipher* cipher,
    const byte *plain_text, int ptext_len) {
  // Initialize
  byte key[SymmetricCipher::KEY_SIZE];
  byte nonce[SymmetricCipher::NONCE_SIZE];
  Random rand;
  rand.RandomBytes(key, SymmetricCipher::KEY_SIZE);
  rand.RandomBytes(nonce, SymmetricCipher::NONCE_SIZE);
  EXPECT_TRUE(cipher->setKey(key)) << GetLastErrorMessage();

  // Encrypt
  std::vector<byte> cipher_text;
  EXPECT_TRUE(cipher->encrypt(nonce, plain_text, ptext_len, &cipher_text))
      << GetLastErrorMessage();

  // Decrypt
  std::vector<byte> recovered_text;
  EXPECT_TRUE(cipher->decrypt(nonce, cipher_text.data(), cipher_text.size(),
      &recovered_text)) << GetLastErrorMessage();

  // Compare
  EXPECT_EQ(std::string((const char*)recovered_text.data(),
                        recovered_text.size()),
            std::string((const char*)plain_text));
}

TEST(SymmetricCipherTest, TestManyStrings) {
  SymmetricCipher cipher;

  // Test once with each line separately.
  for (int i = 0; i < kNumLines; i++) {
    doSymmetricCipherTest(&cipher, (const byte*) kLines[i],
                             strlen(kLines[i]));
  }

  // Test once with all lines together.
  std::string all_lines;
  for (int i = 0; i < kNumLines; i++) {
    all_lines += kLines[i];
  }
  doSymmetricCipherTest(&cipher, (const byte*) all_lines.data(),
                           all_lines.size());

  // Test once with a longer string: Repeat string 32 times.
  for (int i = 0; i < 5; i++) {
    all_lines += all_lines;
  }
  doSymmetricCipherTest(&cipher, (const byte*) all_lines.data(),
                           all_lines.size());
}

// This function is invoked by the PublicCipherTest
// It encrypts and then decrypts |plain_text| and checks that the
// recovered text is equal to the plain text.
void doPublicCipherTest(PublicCipher* public_cipher,
    const byte *plain_text, int ptext_len,
    const byte public_key[PublicCipher::PUBLIC_KEY_SIZE],
    const byte private_key[PublicCipher::PRIVATE_KEY_SIZE]) {

  // Encrypt
  std::vector<byte> public_key_part(PublicCipher::PUBLIC_KEY_SIZE);
  std::vector<byte> salt(128 / 8);
  std::vector<byte> nonce(PublicCipher::NONCE_LEN);
  std::vector<byte> cipher_text;
  EXPECT_TRUE(public_cipher->setPublicKey(public_key)) << GetLastErrorMessage();
  EXPECT_TRUE(public_cipher->encrypt(plain_text, ptext_len,
                                    &public_key_part, &salt, &nonce,
                                    &cipher_text))
      << GetLastErrorMessage();

  // Decrypt
  std::vector<byte> recovered_text;
  EXPECT_TRUE(public_cipher->setPrivateKey(private_key))
      << GetLastErrorMessage();
  EXPECT_TRUE(public_cipher->decrypt(public_key_part.data(),
                                    public_key_part.size(),
                                    salt.data(), salt.size(),
                                    nonce.data(),
                                    cipher_text.data(), cipher_text.size(),
                                    &recovered_text))
      << GetLastErrorMessage();

  // Compare
  EXPECT_EQ(std::string((const char*)recovered_text.data(),
                        recovered_text.size()),
            std::string((const char*)plain_text));

  // Decrypt with flipped salt
  salt[0] ^= 0x1;  // flip a bit in the salt
  EXPECT_FALSE(public_cipher->decrypt(public_key_part.data(),
                                      public_key_part.size(),
                                      salt.data(), salt.size(),
                                      nonce.data(),
                                      cipher_text.data(), cipher_text.size(),
                                      &recovered_text))
      << GetLastErrorMessage();

  // Decrypt with modified public_key_part
  salt[0] ^= 0x1;  // flip salt bit back
  public_key_part[2] ^= 0x1;  // flip any bit except in first byte (due to 
                              // X9.62 serialization)
  EXPECT_FALSE(public_cipher->decrypt(public_key_part.data(),
                                      public_key_part.size(),
                                      salt.data(), salt.size(),
                                      nonce.data(),
                                      cipher_text.data(), cipher_text.size(),
                                      &recovered_text))
      << GetLastErrorMessage();
}

TEST(PublicKeyCipherTest, Test) {
  PublicCipher public_cipher;
  byte kPublicKey[PublicCipher::PUBLIC_KEY_SIZE];
  byte kPrivateKey[PublicCipher::PRIVATE_KEY_SIZE];

  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);

  // Test with five different key pairs
  // TODO(pseudorandom:) Test is flaky. Succeeds with 500 key pairs, fails
  // with 5000. Investigate.
  for (int times = 0; times < 5; ++times) {
    EXPECT_TRUE(EC_KEY_generate_key(eckey)) << GetLastErrorMessage();

    // Set kPublicKey
    EC_POINT *ecpoint = EC_POINT_dup(EC_KEY_get0_public_key(eckey),
                                     EC_KEY_get0_group(eckey));
    EXPECT_TRUE(EC_POINT_point2oct(EC_KEY_get0_group(eckey),
                                   ecpoint,
                                   POINT_CONVERSION_COMPRESSED,
                                   kPublicKey,
                                   PublicCipher::PUBLIC_KEY_SIZE,
                                   nullptr)) << GetLastErrorMessage();

    // Set kPrivateKey
    BIGNUM *bn_private_key = BN_dup(EC_KEY_get0_private_key(eckey));
    const size_t PKEY_SIZE = PublicCipher::PRIVATE_KEY_SIZE;
    EXPECT_TRUE(BN_bn2bin(bn_private_key, kPrivateKey) <= PKEY_SIZE);

    // Test once with each line separately.
    for (int i = 0; i < kNumLines; i++) {
      doPublicCipherTest(&public_cipher, (const byte*) kLines[i],
                         strlen(kLines[i]), kPublicKey, kPrivateKey);
    }

    // Test once with all lines together.
    std::string all_lines;
    for (int i = 0; i < kNumLines; i++) {
      all_lines += kLines[i];
    }
    doPublicCipherTest(&public_cipher, (const byte*) all_lines.data(),
                       all_lines.size(), kPublicKey, kPrivateKey);

    // Test once with a longer string: Repeat string 32 times.
    for (int i = 0; i < 5; i++) {
      all_lines += all_lines;
    }
    doPublicCipherTest(&public_cipher, (const byte*) all_lines.data(),
                       all_lines.size(), kPublicKey, kPrivateKey);
    
    // Free
    BN_free(bn_private_key);
    EC_POINT_free(ecpoint);
  }
  EC_KEY_free(eckey);
}

#if 0
TEST(PublicKeyCipherTest, Test_Debug) {
  // Initialize new EC key on curve NIST secp256r1
  byte key[100];
  size_t key_len;

  EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  EC_KEY *eckey2 = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  if(!EC_KEY_generate_key(eckey))
    std::printf(">>>>>>>>> Error generating fresh key pair.\n");

  EC_POINT *ecpoint = EC_POINT_dup(EC_KEY_get0_public_key(eckey),
                                   EC_KEY_get0_group(eckey));
  
  byte serialized_ec_key[50];
  size_t len_serialized = EC_POINT_point2oct(EC_KEY_get0_group(eckey),
                                             ecpoint,
                                             POINT_CONVERSION_COMPRESSED,
                                             serialized_ec_key, 100, nullptr);
  std::printf(">>>>>>>>>> Length: %zd.\n", len_serialized);
  for (int i = 0; i < len_serialized; i++) {
    std::printf("%x:", serialized_ec_key[i]);
  }
  
  std::printf("\n");

  if(!EC_KEY_generate_key(eckey2))
    std::printf(">>>>>>>>> Error generating fresh key pair.\n");
  
  // Set EVP public keys with eckey
  EVP_PKEY *pkey = EVP_PKEY_new();
  if(!EVP_PKEY_set1_EC_KEY(pkey, eckey)) {
    std::printf(">>>>>>>>> Error setting EC key into pkey.\n");
  }

  // Setup public key context with pkey
  // EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
  // EVP_PKEY_CTX_free(ctx);
  EVP_PKEY_CTX *ctx;
  ctx = EVP_PKEY_CTX_new(pkey, nullptr);

  EVP_PKEY *pkey2 = EVP_PKEY_new();
  if(!EVP_PKEY_set1_EC_KEY(pkey2, eckey2))
    std::printf(">>>>>>>>> Error setting EC key into pkey.\n");

  if(!EVP_PKEY_derive_init(ctx))
    std::printf(">>>>>>>>> Error initializing key derivation.\n");

  if(!EVP_PKEY_derive_set_peer(ctx, pkey2)) {
    std::printf(">>>>>>>>> Error setting peer.\n");
  }

  if(!EVP_PKEY_derive(ctx, key, &key_len))
    std::printf(">>>>>>>>> Error deriving key.\n");

  std::printf(">>>>>>>>> Key length: %zd\n", key_len);
  for (int i = 0; i < key_len; i++) {
    std::printf("%x:", key[i]);
  }
  
  std::printf("\n");

  EVP_PKEY_CTX *ctx2 = EVP_PKEY_CTX_new(pkey2, nullptr);

  if(!EVP_PKEY_derive_init(ctx2))
    std::printf(">>>>>>>>> Error initializing key derivation.\n");

  if(!EVP_PKEY_derive_set_peer(ctx2, pkey)) {
    std::printf(">>>>>>>>> Error setting peer.\n");
    std::cout << GetLastErrorMessage() << std::endl;
  }

  if(!EVP_PKEY_derive(ctx2, key, &key_len))
    std::printf(">>>>>>>>> Error deriving key.\n");

  std::printf(">>>>>>>>> Key length: %zd\n", key_len);
  for (int i = 0; i < key_len; i++) {
    std::printf("%x:", key[i]);
  }

  std::printf("\n");

  byte salt[128 / 8];
  byte out_key[128 / 8];
  if(!RAND_bytes(salt, sizeof(salt) / sizeof(byte)))
    std::printf(">>>>>>>> Error generating rand bytes for salt.\n");

  std::string info = "";

  if(!HKDF(out_key, 128 / 8, EVP_sha256(),
          key, sizeof(key) / sizeof(byte),
          salt, sizeof(salt) / sizeof(byte),
          nullptr, 0)) {
          // reinterpret_cast<const uint8_t*>(info.data()), info.length())) {
    std::printf(">>>>>>>> Error applying HKDF.\n"); 
  }

  for (int i = 0; i < 128 / 8; i++) {
    std::printf("%x:", out_key[i]);
  }

  std::printf("\n");
  
  // Clean up
  RAND_cleanup();
  EVP_PKEY_free(pkey);
  EVP_PKEY_CTX_free(ctx);
  std::printf(">>>>>>>>> DONE WITH PKEY EXPERIMENTATION >>>>>>>>>>.\n");
}
#endif

}  // namespace crypto

}  // namespace cobalt

