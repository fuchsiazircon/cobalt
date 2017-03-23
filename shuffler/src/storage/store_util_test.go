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

package storage

import "testing"

func TestSetPaginationToken(t *testing.T) {
	// valid paginationToken input
	for _, pt := range []string{"", "abcd"} {
		for _, val := range []string{"", "pqrs", "1234"} {
			setPaginationToken(&pt, val)
			if pt != val {
				t.Errorf("got [%s], want [%s]", pt, val)
			}
		}
	}

	// invalid paginationToken input
	var pt *string
	setPaginationToken(pt, "123")
	if pt != nil {
		t.Errorf("got [%s], want [%s]", *pt, "123")
	}
}
