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
	"bytes"
	"testing"
)

var (
	max = uint64(999) // upper limit of the random number range
	num = uint32(7)   // length of the random string generated
)

func TestDeterministicRandom(t *testing.T) {
	r := &DeterministicRandom{}

	bytes1 := r.RandomBytes(num)
	bytes1Str := string(bytes1)
	if bytes.Equal(bytes1, make([]byte, num)) {
		t.Errorf("got [%v], want random string", bytes1Str)
	}

	bytes2 := r.RandomBytes(num)
	if bytes.Equal(bytes1, bytes2) {
		t.Errorf("got [%v], want a random string", bytes1Str)
	}

	if len(bytes1Str) != int(num) {
		t.Errorf("got string [%v], expecting a string of length [%d]", bytes1Str, num)
	}

	// invalid max
	_, err := r.RandomUint64(0)
	if err == nil {
		t.Errorf("got success, expected error for [0] max value")
	}

	_, err = r.RandomUint64(1<<63 + 1)
	if err == nil {
		t.Errorf("got success, expected error for [1<<63 + 1] max value")
	}

	// valid max value
	n, err := r.RandomUint64(max)
	if err != nil {
		t.Errorf("got error [%v], want success", err)
	}
	if n >= max {
		t.Errorf("got [%d], want a random integer between [0] and [%d]", n, max)
	}

	// subsequent random number generation
	m, err := r.RandomUint64(max)
	if err != nil {
		t.Errorf("got error [%v], want success", err)
	}
	if n == m {
		t.Errorf("got [%d], expected randomness in next generated number", m)
	}
}

func TestSecureRandom(t *testing.T) {
	r := SecureRandom{}

	bytes1 := r.RandomBytes(num)
	bytes1Str := string(bytes1)
	if bytes.Equal(bytes1, make([]byte, num)) {
		t.Errorf("got [%v], want a random string", bytes1Str)
	}

	bytes2 := r.RandomBytes(num)
	if bytes.Equal(bytes1, bytes2) {
		t.Errorf("got [%v], expected a random string on every call", string(bytes2))
	}

	if len(bytes1Str) != int(num) {
		t.Errorf("got string [%v], expecting a string of length [%d]", bytes1Str, num)
	}

	// invalid max
	_, err := r.RandomUint64(0)
	if err == nil {
		t.Errorf("got success, expected error for [0] max value")
	}

	_, err = r.RandomUint64(1<<63 + 1)
	if err == nil {
		t.Errorf("got success, expected error for [1<<63 + 1] max value")
	}

	// valid max
	n, err := r.RandomUint64(max)
	if err != nil {
		t.Errorf("got error [%v], want success", err)
	}
	if n >= max {
		t.Errorf("got [%d], want a random integer between [0] and [%d]", n, max)
	}

	// subsequent random number generation within the range
	m, err := r.RandomUint64(max)
	if err != nil {
		t.Errorf("got error [%v], want success", err)
	}

	if n == m {
		t.Errorf("got [%d], expected randomness in next generated number", m)
	}
}
