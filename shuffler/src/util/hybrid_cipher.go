// Copyright 2017 The Fuchsia Authors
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

package util

// NOTE: All three sizes below specify a number of bytes (not bits.)
const publicKeySize = 33 // One byte extra for X9.62 serialization
const privateKeySize = 256 / 8
const saltSize = 128 / 8 // Salt for HKDF
const publicKeyFingerprintSize = 256 / 8

// HybridCipherCrypter provides an implementation for crypter interface using
// ECDH public-key hybrid encryption. The algorithm implemented is as follows:
//
// Public key = g^x in an elliptic curve group (NIST P256) represented in
// X9.62 serialization with a compressed point representation.
//
// Private key = x stored in bytes and interpreted as a big-endian number (as
// in the interface of BN_bin2bn in boringssl)
//
// Enc(public key, message):
//
//    1. Samples a fresh EC keypair (g^y, y)
//    2. Samples a salt
//    3. Computes symmetric key = HKDF(g^y, g^xy, salt) with SHA512
//    compression function (also, see Note 2)
//    4. (Symmetric) encrypts message using SymmetricCipher::encrypt with key
//    and all-zero nonce into ciphertext
//    5. Publishes (public_key_part, salt, symmetric_ciphertext) as the hybrid
//    ciphertext, where public_key_part is the X9.62 serialization of g^y.
//
// Dec(private key, hybrid_ciphertext)
//    where hybrid_ciphertext = (public_key_part, salt, symmetric_ciphertext)):
//
//    1. Computes symmetric key = HKDF(g^y, g^xy, salt) with SHA512
//    compression function from private key (x) and public_key_part (g^y)
//    2. (Symmetric) decrypts symmetric_ciphertext using
//    SymmetricCipher::decrypt with key and all-zero nonce.
//
// An instance of HybridCipher may be used repeatedly for multiple
// encryptions or decryptions. The method set_public_key() must be used before
// encryptions and set_private_key() must be used before decryptions.
//
// Note 1: We choose to fix the nonce (to all-zeroes) to save on overhead. This
// is particularly useful when we're encrypting small plaintexts. For more
// information, see https://goto.google.com/aes-gcm-zero-nonce-security
//
// Note 2: This implements the ECIES way of deriving a shared key from ECDH as
// outlined in an ISO standard draft: http://www.shoup.net/iso/std6.pdf. The
// same construction hashing g^y and key length is given in the HEG
// construction in Section 10.1 in http://www.shoup.net/papers/cca2.pdf
//
// TODO(pseudorandom): Can we eliminate salt and save space without
// compromising security? Probably not.
type HybridCipherCrypter struct {
	publicKey  []byte
	privateKey []byte
}

// NewHybridCipherCrypter returns a new HybridCipherCrypter.
func NewHybridCipherCrypter() *HybridCipherCrypter {
	return &HybridCipherCrypter{
		key: key,
	}
}

// GenerateKeyPair generates a cryptographically secure public/private key pair
// appropriate for use by an instance of HybridCipher. Returns true on success.
func (c *HybridCipherCrypter) GenerateKeyPair(publicKey []byte, privateKey []byte) bool {
	return true
}

// GenerateKeyPairPEM generates a cryptographically secure public/private key
// pair appropriate for use by an instance of HybridCipher. Returns true on
// success.
func (c *HybridCipherCrypter) GenerateKeyPairPEM() (string, string) {
	return "", ""
}

// SetPublicKey sets the public key for encryption. One of the two
// set_public_key* methods must be invoked at least once before Encrypt is
// called. Using decryption after set_public_key* is undefined behavior.
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
// |key| must have length |PUBLIC_KEY_SIZE| and be X9.62 serialized
func (c *HybridCipherCrypter) SetPublicKey(key []byte) bool {
	return true
}

// GetPublicKeyFingerprint returns the SHA256 |fingerprint| of this
// HybridCipher's public key. Returns true for success or false for failure.
func (c *HybridCipherCrypter) GetPublicKeyFingerprint() []byte {
	return ""
}

// SetPublicKeyPEM sets the PEM encoding of a public key as would be passed
// to |set_public_key|.
func (c *HybridCipherCrypter) SetPublicKeyPEM(keyPEM string) bool {
	return true
}

// SetPrivateKey sets the private key for decryption. One of the two
// set_private_key* methods must be invoked at least once before Decrypt is
// called. Using encryption after set_private_key* is undefined behavior.
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
// |key| must have length |PRIVATE_KEY_SIZE| and will be
// interpreted as big-endian big integer.
func (c *HybridCipherCrypter) SetPrivateKey(key []byte) bool {
	return true
}

// SetPrivateKeyPEM sets the PEM encoding of a private key as would be passed
// to |set_private_key|.
func (c *HybridCipherCrypter) SetPrivateKeyPEM(keyPEM string) bool {
	return true
}

// Encrypt performs ECDH-based hybrid encryption
//
// |ptext| The plain text to be encrypted
//
// |ptext_len| The number of bytes of plain text
//
// |hybrid_ctext| A pointer to a vector that will be modified to
// contain the hybrid ciphertext.
//
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
// Returns encrypted |ciphertext| on success or an error on failure.
func (c *HybridCipherCrypter) Encrypt(plaintext []byte, nonce []byte) (ciphertext []byte, err error) {
}

// Decrypt performs ECDH-based hybrid decryption.
//
// |hybrid_ctext| The hybrid ciphertext to be decrypted.
//
// |hybrid_ctext_len| The number of bytes of hybrid ciphertext.
//
// |ptext| A pointer to a vector that will be modified to contain the
// recovered plaintext.
//
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
func (c *HybridCipherCrypter) Decrypt(ciphertext []byte, nonce []byte) (plaintext []byte, err error) {
}

// EncryptInternal performs ECDH-based hybrid encryption
//
// |ptext| The plain text to be encrypted
//
// |ptext_len| The number of bytes of plain text
//
// The output is represented in three parts which will be written to
// |public_key_part_out|, |salt_out| and |symmetric_ctext_out| respectively
//
// |public_key_part_out| must point to a buffer of size |PUBLIC_KEY_SIZE|.
// The X9.62 serialization of g^y will be written there
//
// |salt| is a pointer to a vector that will be modified to store a random
// salt of size |SALT_SIZE|
//
// |symmetric_ctext_out| A pointer to a vector that will be modified to
// contain the ciphertext under the derived symmetric key
//
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
func (c *HybridCipherCrypter) EncryptInternal(plaintext []byte, nonce []byte) (symmetricCiphertext []byte, salt []byte, publicKeyPart []byte, err error) {
}

// DecryptInternal performs ECDH-based hybrid decryption.
//
// |public_key_part| must have length |PUBLIC_KEY_SIZE| and be an X9.62
// encoded elliptic curve group element. After invoking
// HybridCipher::Encrypt() the argument |public_key_part_out| will contain
// such a value
//
// |salt| The salt to be used in the HKDF step in decryption. Must have size
// |SALT_SIZE|
//
// |symmetric_ctext| The ciphertext to be decrypted.
//
// |symmetric_ctext_len| The number of bytes of symmetric ciphertext.
//
// |ptext| A pointer to a vector that will be modified to contain the
// recovered plaintext.
//
// Returns true for success or false for failure. Use the functions
// in errors.h to obtain error information upon failure.
func (c *HybridCipherCrypter) DecryptInternal(publicKeyPart []byte, salt []byte, symmetricCiphertext []byte) (plaintext []byte, err error) {
}
