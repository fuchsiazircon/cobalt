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
	cryptorand "crypto/rand"
	"math/big"
	mathrand "math/rand"
)

// Random is an interface that provides utility functions for generating random
// bytes, and integers.
type Random interface {
	// RandomBytes returns specified |num| bytes of random data from a uniform
	// distribution.
	RandomBytes(num uint32) []byte

	// RandomUint64 returns a uniformly random integer in the range [0, max).
	RandomUint64(max uint64) (uint64, error)
}

// DeterministicRandom uses a deterministic PRNG to generate random values
// using the less secure "math/rand" library apis.
type DeterministicRandom struct {
	rand *mathrand.Rand
}

// NewDeterministicRandom creates and seeds the Deterministic PRNG.
func NewDeterministicRandom() *DeterministicRandom {
	// Typically a non-fixed seed should be used, such as time.Now().UnixNano().
	// Using a fixed seed here will produce the same output on every run.
	return &DeterministicRandom{
		rand: mathrand.New(mathrand.NewSource(1)),
	}
}

// RandomBytes returns specified |num| bytes of random data from a uniform
// distribution.
func (r *DeterministicRandom) RandomBytes(num uint32) []byte {
	var bytes = make([]byte, num)
	r.rand.Read(bytes)
	return bytes
}

// RandomUint64 returns a uniformly random integer in the range [0, max).
func (r *DeterministicRandom) RandomUint64(max uint64) (uint64, error) {
	// Int63n returns a non-negative int64 pseudo-random number in [0,max).
	return uint64(r.rand.Int63n(int64(max))), nil
}

// SecureRandom generates non-deterministic random values using the secure
// crypto/rand PRNG.
type SecureRandom struct{}

// RandomBytes returns specified |num| bytes of random data from a uniform
// distribution.
func (r *SecureRandom) RandomBytes(num uint32) []byte {
	var bytes = make([]byte, num)
	// The slice should now contain random bytes instead of only zeroes.
	cryptorand.Read(bytes)

	return bytes
}

// RandomUint64 returns a uniformly random integer in the range [0, max).
func (r *SecureRandom) RandomUint64(max uint64) (uint64, error) {
	nBig, err := cryptorand.Int(cryptorand.Reader, big.NewInt(int64(max)))
	if err != nil {
		return 0, err
	}
	return uint64(nBig.Int64()), nil
}
