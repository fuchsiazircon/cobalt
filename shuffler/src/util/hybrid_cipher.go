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

import (
	"crypto/rand"
	"crypto/sha256"
	"crypto/sha512"
	"io"
)

// NOTE: All three sizes below specify a number of bytes (not bits.)
// const publicKeySize = 33 // One byte extra for X9.62 serialization
// const privateKeySize = 256 / 8

//const zeroNonce = make([]byte, SymmetricCipherNonceSize)
const zeroNonce = 0x00

// fingerprintSize specifies how long the public key fingerprint should be.
const fingerprintSize = 256 / 8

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

// NewHybridCipherCrypter returns a new HybridCipherCrypter on success and an
// error on failure.
func NewHybridCipherCrypter() (*HybridCipherCrypter, error) {
	pubKey, privKey, err := generateECDHKeyPair()
	if err != nil {
		return nil, err
	}
	return &HybridCipherCrypter{
		pubKey:  pubKey,
		privKey: privKey,
	}, nil
}

// generateECDHKeyPair generates a cryptographically secure public/private key
// pair appropriate for use by an instance of HybridCipher. Returns true on
// success.
func generateECDHKeyPair() (pubKey []byte, privKey []byte, err error) {
	e := NewEllipticECDH()
	privKey, publicKey, err := e.GenerateKey(rand.Reader)
	if err != nil {
		return
	}

	pubKey := e.SerializePublicKey(publicKey)
	return
}

// GetPublicKeyFingerprint returns first |fingerprintSize| characters from
// SHA256 fingerprint of the given HybridCipher's |c| public key.
//
// Panics if |c| is not set.
func (c *HybridCipherCrypter) GetPublicKeyFingerprint() []byte {
	if c == nil {
		panic("HybridCipherCrypter is nil")
	}

	return sha256.Sum256([]byte(c.pubKey))[:fingerprintSize]
}

// EncryptWithDefaultNonce performs ECDH-based hybrid encryption on |plaintext|
// using all zero nonce and returns encrypted |ciphertext| on success or an
// error on failure.
//
// Panics if |c| is nil.
func (c *HybridCipherCrypter) EncryptWithDefaultNonce(plaintext []byte) (ciphertext []byte, err error) {
	if c == nil {
		panic("HybridCipherCrypter is nil")
	}

	// For hybrid mode, we can fix the nonce to all zeroes without losing
	// security. See: https://goto.google.com/aes-gcm-zero-nonce-security
	return c.Encrypt(plaintext, zeroNonce)
}

// Encrypt performs ECDH-based hybrid encryption on |plaintext| using the given
// |nonce| and returns encrypted |ciphertext| on success or an error on failure.
//
// Panics if |c| is nil.
func (c *HybridCipherCrypter) Encrypt(plaintext []byte, nonce []byte) (ciphertext []byte, err error) {
	if c == nil {
		panic("HybridCipherCrypter is nil")
	}

	if plaintext == nil {
		err = grpc.Errorf(codes.InvalidArgument, "plaintext is nil")
		return
	}

	// generate ECDH shared key
	sharedKey, err = c.e.GenerateSharedKey(c.privKey, c.pubKey)
	if err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating ecdh shared key: %v", err)
		return
	}

	// use SHA512 hash function for HKDF
	hash := sha512.New

	// Fill salt with random bytes
	const saltSize = 128 / 8
	salt := make([]byte, saltSize)
	n, err := io.ReadFull(rand.Reader, salt)
	if n != len(salt) || err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating salt: %v", err)
		return
	}

	// Derive hkdfDerivedKey by running HKDF with SHA512 and random salt
	hkdfInput := make([]byte, SymmetricCipherKeySize)
	hkdfInput = append(hkdfInput, c.pubKey.part)
	hkdfInput = append(hkdfInput, sharedKey)
	hkdf := hkdf.New(hash, hkdfInput, salt, nil)

	hkdfDerivedKey := make([]byte, SymmetricCipherKeySize)
	n, err = io.ReadFull(hkdf, hkdfDerivedKey)
	if n != SymmetricCipherKeySize || err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating symmetric cipher key: %v", err)
		return
	}

	sc, err = NewSymmetricCipherCrypter(hkdfDerivedKey)
	if err != nil {
		err = grpc.Errorf(codes.Internal, "symmetric cipher failed: %v", err)
		return
	}

	symmetricCiphertext, err = sc.Encrypt(plaintext, nonce)
	if err != nil {
		err = grpc.Errorf(codes.Internal, "symmetric cipher encryption failed: %v", err)
	}

	ciphertext = append(ciphertext, c.pubKey.part)
	ciphertext = append(ciphertext, salt)
	ciphertext = append(ciphertext, symmetricCiphertext)
	return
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
