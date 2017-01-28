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

// Unit tests for testing both MemStore and PersistentStore interfaces.

package storage

import (
	"reflect"
	"testing"

	shufflerpb "cobalt"
)

// makeMemTestStore creates in-memory |TestStore|.
func makeMemTestStore(t *testing.T) *TestStore {
	return &TestStore{
		store: NewMemStore(),
	}
}

func TestEmptyMemStore(t *testing.T) {
	s := makeMemTestStore(t)
	s.doTestEmptyStore(t, false)
	ResetStoreForTesting(s.store, true)
}

func TestAddAndGetObservationsForMemStore(t *testing.T) {
	s := makeMemTestStore(t)
	s.doTestAddAndGetObservations(t)
	ResetStoreForTesting(s.store, true)
}

func TestAddGetAndDeleteObservationsForMemStore(t *testing.T) {
	s := makeMemTestStore(t)
	s.doTestAddGetAndDeleteObservations(t)
	ResetStoreForTesting(s.store, true)
}

func TestShuffleObservationsForMemStore(t *testing.T) {
	s := makeMemTestStore(t)
	s.doTestShuffle(t)
	ResetStoreForTesting(s.store, true)
}

// TestShuffle is an unit test on shuffle() method.
func TestShuffle(t *testing.T) {
	num := 10
	// Create the input test ObservationVals.
	testObVals := make([][]*shufflerpb.ObservationVal, 2)
	// empty list
	testObVals[0] = append(testObVals[0], &shufflerpb.ObservationVal{})
	// list with num vals
	testObVals[1] = MakeRandomObservationVals(num)

	for _, testObVal := range testObVals {
		shuffledObVal := shuffle(testObVal)

		// Check that basic shuffling occurred.
		if reflect.DeepEqual(shuffledObVal, testObVal) {
			// Skip empty lists
			if len(testObVal) >= 1 && testObVal[0].EncryptedObservation != nil {
				t.Error("error in shuffling observations")
			}
		}
	}
}

// TestMemStoreConcurrency tests that the MemStore correctly handles multiple
// goroutines accessing the same DB instance.
/*
func TestMemStoreConcurrency(t *testing.T) {
	store := NewMemStore()

	// Launch 100 goroutines to simulate multiple instances trying to insert
	// concurrently.
	var wg sync.WaitGroup
	for i := 1; i <= 100; i++ {
		wg.Add(1)
		go func(store *MemStore, index int, t *testing.T) {
			defer wg.Done()
			createAndInsertObservation(store, index, t)
		}(store, i, t)
	}
	wg.Wait()

	// Check that all 100 keys are saved correctly.
	lookupAndVerify := func(store *MemStore, index int, t *testing.T) {
		om := createObservationMetaData(index)
		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("got error %v, expected non-empty content", err)
		} else if len(obVals) != 1 {
			t.Errorf("got [%d] ObservationVals, expected [1] ObservationVal", len(obVals))
		}
	}

	for i := 1; i <= 100; i++ {
		wg.Add(1)
		go func(store *MemStore, index int, t *testing.T) {
			defer wg.Done()
			lookupAndVerify(store, index, t)
		}(store, i, t)
	}
	wg.Wait()

	// Delete 5 keys concurrently
	deleteAndVerify := func(store *MemStore, index int, t *testing.T) {
		om := createObservationMetaData(index)
		if err := store.EraseAll(om); err != nil {
			t.Errorf("got error %v, expected successful deletion for metric [%v]", err, om)
		}
	}

	for i := 1; i <= 5; i++ {
		wg.Add(1)
		go func(store *MemStore, index int, t *testing.T) {
			defer wg.Done()
			deleteAndVerify(store, index, t)
		}(store, i*7, t)
	}
	wg.Wait()

	// Retrieve stored observation contents for one of the deleted keys
	deletedIndex := 14
	om := createObservationMetaData(deletedIndex)
	if _, err := store.GetObservations(om); err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
		t.Errorf("got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
	}

	// Verify count of saved keys after concurrent deletion
	if keys, _ := store.GetKeys(); len(keys) != 95 {
		t.Errorf("got [%d] keys, expected [95]", len(keys))
	}
}
*/
