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
	"crypto/aes"
	"crypto/cipher"

	"github.com/golang/glog"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"
)

// keySize is the allowed length in bytes for AES key in SymmetricCipherCrypter
// interface to perform 128-bit encryption operations.
const keySize = 16

// nonceSize is the allowed length in bytes for the nonce string in
// SymmetricCipherCrypter interface.
const nonceSize = 16

// Crypter interface provides functionality to encrypt and decryt text.
type Crypter interface {
	Encrypt(plaintext []byte, nonce []byte) (ciphertext []byte, err error)
	Decrypt(ciphertext []byte, nonce []byte) (plaintext []byte, err error)
}

// SymmetricCipherCrypter implements the AEAD version of Crypter interface.
// AEAD is a cipher mode providing authenticated encryption with associated
// data. For a description of the methodology, see
// https://golang.org/pkg/crypto/cipher/
//
// An instance of SymmetricCipher may be used repeatedly for multiple
// encryptions or decryptions.
type SymmetricCipherCrypter struct {
	// AES key, either 16, 24 or 32 bytes to select AES-128, AES-192 or AES-256.
	key []byte
}

// NewSymmetricCipherCrypter returns a new SymmetricCipherCrypter for the given
// |aes_key|. Panics if the length of |aes_key| is not 16 bytes.
func NewSymmetricCipherCrypter(aesKey []byte) *SymmetricCipherCrypter {
	if len(aesKey) != keySize {
		panic("AES key must be 16 bytes")
	}

	return &SymmetricCipherCrypter{
		key: aesKey,
	}
}

// Encrypt performs AEAD encryption on the |plaintext| using
// SymmetricCipherCrypter. |nonce| must have length |nonceSize|. It is
// essential that the same (key, nonce) pair never be used to encrypt two
// different plain texts. If re-using the same key multiple times you *must*
// change the nonce or the resulting encryption will not be secure.
//
// Returns encrypted |ciphertext| on success or an error on failure.
func (c *SymmetricCipherCrypter) Encrypt(plaintext []byte, nonce []byte) (ciphertext []byte, err error) {
	if plaintext == nil {
		err = grpc.Errorf(codes.InvalidArgument, "plaintext is empty")
		return
	}

	if len(nonce) != nonceSize {
		err = grpc.Errorf(codes.InvalidArgument, "nonce must be %d bytes", nonceSize)
		return
	}

	glog.V(4).Infoln("Encryption in progress...")
	block, err := aes.NewCipher(c.key)
	if err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating cipher: %v", err)
		return
	}

	aesgcm, err := cipher.NewGCMWithNonceSize(block, len(nonce))
	if err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating block cipher: %v", err)
		return
	}

	ciphertext = aesgcm.Seal(nil, nonce, plaintext, nil)
	return
}

// Decrypt performs AEAD decryption on the given |ciphertext| using
// SymmetricCipherCrypter. |nonce| must have length |nonceSize|.
//
// Returns decrypted |plaintext| on success or an error on failure.
func (c *SymmetricCipherCrypter) Decrypt(ciphertext []byte, nonce []byte) (plaintext []byte, err error) {
	if ciphertext == nil {
		err = grpc.Errorf(codes.InvalidArgument, "ciphertext is empty")
		return
	}

	if len(nonce) != nonceSize {
		err = grpc.Errorf(codes.InvalidArgument, "nonce must be %d bytes", nonceSize)
		return
	}

	glog.V(4).Infoln("Decryption in progress...")
	block, err := aes.NewCipher(c.key)
	if err != nil {
		panic(err.Error())
	}

	aesgcm, err := cipher.NewGCMWithNonceSize(block, len(nonce))
	if err != nil {
		err = grpc.Errorf(codes.Internal, "error in generating block cipher: %v", err)
		return
	}

	plaintext, err = aesgcm.Open(nil, nonce, ciphertext, nil)
	return
}
