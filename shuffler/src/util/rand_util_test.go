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
	"bytes"
	"testing"
)

var (
	max = int64(999) // upper limit of the random number range
	num = uint32(7)  // length of the random string generated
)

func TestDeterministicRandom(t *testing.T) {
	r := &DeterministicRandom{}

	bytes1 := r.GetRandomBytes(num)
	bytes1Str := string(bytes1)
	if bytes.Equal(bytes1, make([]byte, num)) {
		t.Errorf("got [%v], want random string", bytes1Str)
		return
	}

	bytes2 := r.GetRandomBytes(num)
	if !bytes.Equal(bytes1, bytes2) {
		t.Errorf("got [%v], want a deterministic string [%v]", string(bytes2), bytes1Str)
		return
	}

	if len(bytes1Str) != int(num) {
		t.Errorf("got string [%v], expecting a string of length [%d]", bytes1Str, num)
		return
	}

	n := r.GetRandomUint64(max)
	if n >= max {
		t.Errorf("got [%d], want a random integer between [0] and [%d]", n, max)
	}

	m := r.GetRandomUint64(max)
	if n != m {
		t.Errorf("got [%d], want same random number as before [%d]", m, n)
		//t.Errorf("got [%d], expected randomness in next number", m)
		return
	}
}

func TestSecureRandom(t *testing.T) {
	r := SecureRandom{}

	bytes1 := r.GetRandomBytes(num)
	bytes1Str := string(bytes1)
	if bytes.Equal(bytes1, make([]byte, num)) {
		t.Errorf("got [%v], want random string", bytes1Str)
		return
	}

	bytes2 := r.GetRandomBytes(num)
	if bytes.Equal(bytes1, bytes2) {
		t.Errorf("got [%v], expected a random string on every call", string(bytes2))
		return
	}

	if len(bytes1Str) != int(num) {
		t.Errorf("got string [%v], expecting a string of length [%d]", bytes1Str, num)
		return
	}

	n := r.GetRandomUint64(max)
	if n >= max {
		t.Errorf("got [%d], want a random integer between [0] and [%d]", n, max)
	}

	m := r.GetRandomUint64(max)
	if n == m {
		t.Errorf("got [%d], expected randomness in next generated number", m)
		return
	}
}
