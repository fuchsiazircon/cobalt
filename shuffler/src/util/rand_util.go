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

package util

import (
	cryptorand "crypto/rand"
	"math/big"
	mathrand "math/rand"
)

// Random is an interface that provides utility functions for generating random
// bytes, and integers.
type Random interface {
	// GetRandomBytes returns specified |num| bytes of random data from a uniform
	// distribution.
	GetRandomBytes(num uint32) []byte

	// GetRandomUint64 returns a uniformly random integer in the range [0, max).
	GetRandomUint64(max int64) int64
}

// DeterministicRandom uses a deterministic PRNG to generate random values
// using the less secure "math/rand" library apis.
type DeterministicRandom struct{}

// init creates and seeds the Deterministic PRNG.
func (r *DeterministicRandom) init() *mathrand.Rand {
	// Typically a non-fixed seed should be used, such as time.Now().UnixNano().
	// Using a fixed seed will produce the same output on every run.
	return mathrand.New(mathrand.NewSource(99))
}

// GetRandomBytes returns |num| bytes of random data from a uniform
// distribution.
func (r *DeterministicRandom) GetRandomBytes(num uint32) []byte {
	rand := r.init()
	var bytes = make([]byte, num)
	rand.Read(bytes)
	return bytes
}

// GetRandomUint64 returns a uniformly random integer in the range [0, max).
func (r *DeterministicRandom) GetRandomUint64(max int64) int64 {
	rand := r.init()
	// Int63n returns a non-negative int64 pseudo-random number in [0,max).
	return int64(rand.Int63n(max))
}

// SecureRandom generates non-deterministic random values using the secure
// crypto/rand PRNG.
type SecureRandom struct{}

// GetRandomBytes returns |num| bytes of random data from a uniform
// distribution.
func (r *SecureRandom) GetRandomBytes(num uint32) []byte {
	var bytes = make([]byte, num)
	// The slice should now contain random bytes instead of only zeroes.
	cryptorand.Read(bytes)

	return bytes
}

// GetRandomUint64 returns a uniformly random integer in the range [0, max).
func (r *SecureRandom) GetRandomUint64(max int64) int64 {
	nBig, err := cryptorand.Int(cryptorand.Reader, big.NewInt(max))
	if err != nil {
		return -1
	}
	return nBig.Int64()
}
