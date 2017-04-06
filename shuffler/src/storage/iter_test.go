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

import (
	"reflect"
	"shuffler"
	"testing"
)

func TestIterator(t *testing.T) {
	testObVals := MakeRandomObservationVals(50)

	// test against a list with only one entry and multiple entries.
	for _, obVals := range [][]*shuffler.ObservationVal{testObVals[:1], testObVals} {
		mi := NewMemStoreIterator(obVals)

		if mi.Size() != uint64(len(obVals)) {
			t.Errorf("got [%v], expected [%v] ObservationVals", mi.Size(), len(obVals))
		}

		var gotObVals []*shuffler.ObservationVal
		for mi.Next() {
			val, err := mi.Get()
			if err != nil {
				t.Errorf("Get() returned error: %v", err)
			}
			gotObVals = append(gotObVals, val)
		}

		if !reflect.DeepEqual(obVals, gotObVals) {
			t.Errorf("got [%v], expected [%v] ObservationVals", len(gotObVals), len(obVals))
		}
	}
}

func TestIteratorGetAll(t *testing.T) {
	obVals := MakeRandomObservationVals(50)
	mi := NewMemStoreIterator(obVals)

	if gotObVals := mi.GetAll(); !reflect.DeepEqual(obVals, gotObVals) {
		t.Errorf("got [%v], expected [%v] ObservationVals", len(gotObVals), len(obVals))
	}
}

func TestIteratorClose(t *testing.T) {
	obVals := MakeRandomObservationVals(5)
	mi := NewMemStoreIterator(obVals)

	mi.Close()

	if mi.Next() {
		t.Errorf("iterator must be empty after close()")
	}
}
