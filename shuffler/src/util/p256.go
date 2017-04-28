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
	"crypto/elliptic"
	"math/big"
)

// Routine for working with the Elliptic curve NIST P256.
//
// The code in this file was largely cribbed from some code written by Bryan Ford
// in https://go-review.googlesource.com/c/1883/.

var (
	p256 *big.Int
)

func init() {
	p256 = elliptic.P256().Params().P
}

// p256Squre sets z equal to x^2 mod p256
func p256Square(z, x *big.Int) {
	z.Mul(x, x).Mod(z, p256)
}

// p256Mul sets z equal to x*y mod p256
func p256Mul(z, x, y *big.Int) {
	z.Mul(x, y).Mod(z, p256)
}

// isP256 returns whether or not |curve| is P256.
func isP256(curve elliptic.Curve) bool {
	return curve.Params().P == p256
}

// p256Sqrt computes one of the two square roots of x in the field Z/p where
// p = p256 is the prime number associated with the curve NIST P256, if x is
// a quadratic residue (i.e. x is a perfect square.)
//
// Implementation note: because p mod 4 = 3, for any x in Z/p that has a square
// root, sqrt(x) = x^((p+1)/4). See Section 1.5 of "A Course in Computational
// Algebraic Number Theory" by Henri Cohen.
//
// Here we have precomputed that (p+1)/4 is equal to 2^254-2^222+2^190+2^94.
// So this function simply computes x to that power.
//
// If x is not a perfect square then the returned value will be sqrt(-x).
//
// See also "Mathematical routines for the NIST prime elliptic curves" (April 2010)
func p256Sqrt(x *big.Int) *big.Int {
	t1 := new(big.Int)
	p256Square(t1, x)
	p256Mul(t1, t1, x) // t1 = x^(2^2-1)

	t2 := new(big.Int)
	p256Square(t2, t1)
	p256Square(t2, t2)
	p256Mul(t2, t2, t1) // t2 = x^(2^4-1)

	t3 := new(big.Int)
	p256Square(t3, t2)
	for i := 1; i < 4; i++ {
		p256Square(t3, t3)
	}
	p256Mul(t3, t3, t2) // t3 = x^(2^8-1)

	t4 := new(big.Int)
	p256Square(t4, t3)
	for i := 1; i < 8; i++ {
		p256Square(t4, t4)
	}
	p256Mul(t4, t4, t3) // t4 = x^(2^16-1)

	r := new(big.Int)
	p256Square(r, t4)
	for i := 1; i < 16; i++ {
		p256Square(r, r)
	}
	p256Mul(r, r, t4) // r = x^(2^32-1)

	for i := 0; i < 32; i++ {
		p256Square(r, r)
	}
	p256Mul(r, r, x) // r = x^(2^64-2^32+1)

	for i := 0; i < 96; i++ {
		p256Square(r, r)
	}
	p256Mul(r, r, x) // r = x^(2^160-2^128+2^96+1)

	for i := 0; i < 94; i++ {
		p256Square(r, r)
	} // r = x^(2^254-2^222+2^190+2^94) = sqrt(c) mod p256

	return r
}
