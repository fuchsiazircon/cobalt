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

// Unit tests for testing both MemStore and PersistentStore interfaces.

package storage

import (
	"math/rand"
	"os"
	"reflect"
	"strconv"
	"strings"
	"sync"
	"testing"

	shufflerpb "cobalt"
)

// createObservationMetaData constructs fake observation metadata for testing.
func createObservationMetaData(customerID int, projectID int, metricID int, dayIndex int) *shufflerpb.ObservationMetadata {
	return &shufflerpb.ObservationMetadata{
		CustomerId: uint32(customerID),
		ProjectId:  uint32(projectID),
		MetricId:   uint32(metricID),
		DayIndex:   uint32(dayIndex),
	}
}

// createRandomObservationVal constructs fake |ObservationVal| for testing.
func createRandomObservationVal(pubKey string) *shufflerpb.ObservationVal {
	var bytes = make([]byte, 20)
	rand.Read(bytes)
	return &shufflerpb.ObservationVal{
		ArrivalDayIndex: uint32(7), // TODO
		EncryptedObservation: &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     pubKey,
			Ciphertext: bytes},
	}
}

// createAndInsertObservation creates and adds a fake observation into the
// datastore layer.
func createAndInsertObservation(store Store, i int, t *testing.T) {
	if err := store.AddObservation(
		createObservationMetaData(i, 500+i, 1000+i, i%7),
		createRandomObservationVal(strings.Join([]string{"pk"}, strconv.Itoa(i)))); err != nil {
		t.Errorf("got error %v, expected success", err)
	}
}

// reset deletes the database handles after the test is performed.
func reset() {
	defer os.RemoveAll("/tmp/shuffler_db")
}

// getStores creates and initializes different data stores for testing.
func getStores(t *testing.T) []Store {
	// initialize mem store
	memStore := NewMemStore()

	// initialize persistent store by passing the filepath for shuffler_db.
	persistentStore, err := NewPersistentStore("/tmp/shuffler_db")
	if err != nil {
		t.Fatalf("Failed to create a persistent store instance")
	}

	return []Store{memStore, persistentStore}
}

// TestEmptyStore tests that the store returns an error when we try to get a
// status from an empty store.
func TestEmptyStore(t *testing.T) {
	reset()

	for _, store := range getStores(t) {
		if metrics, _ := store.GetKeys(); len(metrics) != 0 {
			t.Errorf("got response with size %d, expected empty list", len(metrics))
		}
	}
}

// TestAddAndDeleteObservations tests that the store correctly handles insert,
// get and delete requests for a single row.
func TestAddGetAndDeleteForSingleObservation(t *testing.T) {
	reset()

	for _, store := range getStores(t) {
		// Add same observations
		om := createObservationMetaData(1, 501, 1001, 2)
		obVal := createRandomObservationVal("pkey1")

		if err := store.AddObservation(om, obVal); err != nil {
			t.Errorf("got error %v, expected success", err)
		}

		// Validate the size of observations
		if obValSize, err := store.GetNumObservations(om); err != nil {
			t.Errorf("got error %v, expected atleast one observation", err)
		} else {
			if obValSize != 1 {
				t.Errorf("got observation count [%d], expected only one observation", obValSize)
			}
		}

		// Retrieve and validate stored observation contents
		if gotObVal, err := store.GetObservations(om); err != nil {
			t.Errorf("got error %v, expected atleast one observation", err)
		} else {
			if len(gotObVal) != 1 {
				t.Errorf("got multiple observations with size [%d], expected only one observation", len(gotObVal))
			}
			if !reflect.DeepEqual(gotObVal[0], obVal) {
				t.Errorf("Got response [%v], expected [%v]", gotObVal, obVal)
			}
		}

		// Get list of saved metrics
		if metrics, _ := store.GetKeys(); len(metrics) == 0 {
			t.Errorf("got empty list, expected metric: %v", om)
		}

		// Remove metric
		if err := store.EraseAll(om); err != nil {
			t.Errorf("got error %v, expected successful deletion", err)
		}

		// Get list of saved metrics, now it should return empty list
		if metrics, _ := store.GetKeys(); len(metrics) != 0 {
			t.Errorf("got response with size %d, expected empty list", len(metrics))
		}
	}
}

// TestAddAndDeleteObservations tests that the store correctly handles insert,
// get and delete requests for multiple rows.
func TestAddGetAndDeleteForMultipleObservations(t *testing.T) {
	reset()

	for _, store := range getStores(t) {
		size := 10

		// Generating fake metrics
		for i := 1; i <= size; i++ {
			createAndInsertObservation(store, i, t)
		}

		// Adding multiple ObservationVals for half of the existing metrics
		randIndex := 0
		for i := 1; i <= size/2; i++ {
			// Pick a random metadata index
			seed := rand.NewSource(42)
			rnd := rand.New(seed)
			for {
				randIndex = rnd.Intn(size)
				if randIndex != 0 {
					break
				}
			}
			// Add 4 more messages to the existing matadata content
			for j := 0; j < 4; j++ {
				createAndInsertObservation(store, randIndex, t)
			}
		}

		// Get list of saved metrics
		if metrics, _ := store.GetKeys(); len(metrics) == 0 {
			t.Errorf("got empty list, expecting valid metrics")
		} else if len(metrics) != size {
			t.Errorf("got [%d] metrics, expected [%d]", len(metrics), size)
		}

		// Retrieve stored observation contents for a sample msg
		om := createObservationMetaData(1, 501, 1001, 1%7)
		if _, err := store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected valid list of observations", err)
		}

		// Retrieve stored observation contents for a key with different msgs
		om = createObservationMetaData(randIndex, 500+randIndex, 1000+randIndex, randIndex%7)

		var obValsLen int
		var err error
		if obValsLen, err = store.GetNumObservations(om); err != nil {
			t.Errorf("got error [%v], expected multiple observations", err)
		} else {
			if obValsLen <= 1 {
				t.Errorf("got [%d] ObservationVals, expected more than one ObservationVal per metric", obValsLen)
			}
		}

		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected a non-zero list of observations", err)
		} else if obValsLen < len(obVals) {
			// TODO(ukode): check for obValsLen != len(obVals) is flaky at times.
			// Need to check if there is a race condition.
			t.Errorf("got [%d] observations, expected [%d] observations", len(obVals), obValsLen)
		}

		// Remove a metric and its associated list of observations
		if err := store.EraseAll(om); err != nil {
			t.Errorf("got error %v, expected successful deletion for metric [%v]", err, om)
		}

		// Retrieve stored observation contents for the deleted metric
		if obVals, err := store.GetObservations(om); len(obVals) != 0 && len(obVals) == obValsLen {
			t.Errorf("got [%d] observations, expected [0]", len(obVals))
		} else if err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
			t.Errorf("got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
		}

		// Get list of saved metrics after deletion
		if metrics, _ := store.GetKeys(); len(metrics) == 0 {
			t.Errorf("got empty list, expecting valid metrics")
		} else if len(metrics) != size-1 {
			t.Errorf("got [%d] metrics, expected [%d]", len(metrics), size-1)
		}
	}
}

// TestMemStoreConcurrency tests that the MemStore correctly handles multiple
// processes accessing the same DB instance.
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

	// Check that all 100 metrics are saved correctly.
	lookupAndVerify := func(store *MemStore, index int, t *testing.T) {
		om := createObservationMetaData(index, 500+index, 1000+index, index%7)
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

	// Delete 5 metrics concurrently
	deleteAndVerify := func(store *MemStore, index int, t *testing.T) {
		om := createObservationMetaData(index, 500+index, 1000+index, index%7)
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

	// Retrieve stored observation contents for oneof the deleted metrics
	deletedIndex := 14
	om := createObservationMetaData(deletedIndex, 500+deletedIndex, 1000+deletedIndex, deletedIndex%7)
	if _, err := store.GetObservations(om); err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
		t.Errorf("got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
	}

	// Verify count of saved metrics after concurrent deletion
	if metrics, _ := store.GetKeys(); len(metrics) != 95 {
		t.Errorf("got [%d] metrics, expected [95]", len(metrics))
	}
}

// TestMemStoreShuffle validates shuffle functionality used in MemStore.
func TestMemStoreShuffle(t *testing.T) {
	// Make test deterministic
	rand.Seed(1)

	num := 10
	// Create the input test ObservationVals.
	testObVals := make([][]*shufflerpb.ObservationVal, 2)
	// empty list
	testObVals[0] = append(testObVals[0], &shufflerpb.ObservationVal{})
	// list with 10 items
	for i := 0; i < num; i++ {
		testObVals[1] = append(testObVals[1], createRandomObservationVal(strings.Join([]string{"pubkey", strconv.Itoa(i)}, "-")))
	}

	for _, testObVal := range testObVals {
		shuffledObVal := shuffle(testObVal)

		// Check that basic shuffling occurred.
		if reflect.DeepEqual(shuffledObVal, testObVal) {
			// Skip empty lists
			if len(testObVal) >= 1 && testObVal[0].EncryptedObservation != nil {
				t.Error("Error in shuffling Observations")
			}
		}
	}
}
