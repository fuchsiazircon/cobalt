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

// RandGenerator is an random generator interface to generate less secure
// deterministic 64 bit random integers or using a more secure
// non-deterministic 64-bit generators using the OS /dev/urandom calls.
type RandGenerator interface {
	GetRandInt(int64) int64
}

// DeterministicRandGenerator generates a deterministic random integer using
// the less secure math/rand apis.
type DeterministicRandGenerator struct{}

// GetRandInt TODO
func (r *DeterministicRandGenerator) GetRandInt(seed int64) int64 {
	return int64(mathrand.Intn(int(seed)))
}

// CryptoSecureRandGenerator generates a non-deterministic random integer using
// the more secure crypto/rand pseudo random generator apis.
type CryptoSecureRandGenerator struct{}

// GetRandInt TODO
func (r *CryptoSecureRandGenerator) GetRandInt(max int64) int64 {
	nBig, err := cryptorand.Int(cryptorand.Reader, big.NewInt(max))
	if err != nil {
		return -1
	}
	return nBig.Int64()
}
