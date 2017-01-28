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
func createRandomObservationVal() *shufflerpb.ObservationVal {
	var bytes = make([]byte, 20)
	rand.Read(bytes)
	return &shufflerpb.ObservationVal{
		ArrivalDayIndex: uint32(1712),
		EncryptedObservation: &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     "analyzer_pub_key",
			Ciphertext: bytes},
	}
}

// createAndInsertObservation creates and adds a fake observation into the
// datastore layer. Random |i| is used as an offset to generate a metadata key
// from base key with params: (1, 200, 1000, 2500), where "1" is the CustomerId,
// "200" is the ProjectId, "1000" is the MetricId and "2500" as the DayIndex.
func createAndInsertObservation(store Store, i int, t *testing.T) {
	if err := store.AddObservation(
		createObservationMetaData(i, 500+i, 1000+i, 2500+i),
		createRandomObservationVal()); err != nil {
		t.Errorf("got error %v, expected success", err)
	}
}

// reset deletes the database handles after the test is performed.
func reset() {
	defer os.RemoveAll("/tmp/shuffler_db")
}

type TestStore struct {
	store Store
}

// TestMemStore tests in-memory implementation.
func TestMemStore(t *testing.T) {
	s := &TestStore{
		store: NewMemStore(),
	}
	s.doTestEmptyStore(t)
	s.doTestAddGetAndDeleteForSingleObservation(t)
	s.doTestAddGetAndDeleteForMultipleObservations(t)
}

// TestPersistentStore tests leveldb implementation.
func TestPersistentStore(t *testing.T) {
	// initialize persistent store by passing the filepath for shuffler_db.
	leveldbStore, err := NewPersistentStore("/tmp/shuffler_db")
	if err != nil {
		t.Fatalf("Failed to create a persistent store instance")
	}
	s := &TestStore{
		store: leveldbStore,
	}
	reset()
	s.doTestEmptyStore(t)
	reset()
	s.doTestAddGetAndDeleteForSingleObservation(t)
	reset()
	s.doTestAddGetAndDeleteForMultipleObservations(t)
	reset()
}

// doTestEmptyStore tests that the store is empty.
func (s *TestStore) doTestEmptyStore(t *testing.T) {
	if keys, err := s.store.GetKeys(); len(keys) != 0 || err != nil {
		t.Errorf("got response %v with error %v, expected empty list", err, keys)
	}
}

// doTestAddAndDeleteObservations tests that the store correctly handles insert,
// get and delete requests for a single row.
func (s *TestStore) doTestAddGetAndDeleteForSingleObservation(t *testing.T) {
	store := s.store

	// Add some observations
	om := createObservationMetaData(1, 501, 1001, 2)
	obVal := createRandomObservationVal()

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

	// Get list of keys from the store
	if keys, _ := store.GetKeys(); len(keys) == 0 {
		t.Errorf("got empty list, expected metric: %v", om)
	}

	// Remove metric
	if err := store.EraseAll(om); err != nil {
		t.Errorf("got error %v, expected successful deletion", err)
	}

	// Get list of keys from the store, now it should return empty list
	if keys, _ := store.GetKeys(); len(keys) != 0 {
		t.Errorf("got response with size %d, expected empty list", len(keys))
	}
}

// TestAddAndDeleteObservations tests that the store correctly handles insert,
// get and delete requests for multiple rows.
func (s *TestStore) doTestAddGetAndDeleteForMultipleObservations(t *testing.T) {
	store := s.store
	const size = 10
	const bucketIndex = 5

	// Generates a deterministic set of 100 fake observations, where for each
	// bucket "i", "i" additional observations are added to that bucket.
	for i := 1; i <= size; i++ {
		createAndInsertObservation(store, i, t)
		for j := 1; j <= i; j++ {
			createAndInsertObservation(store, i, t)
		}
	}

	// Get list of keys from the store
	if keys, _ := store.GetKeys(); len(keys) == 0 {
		t.Errorf("got empty list, expecting valid keys")
	} else if len(keys) != size {
		t.Errorf("got [%d] keys, expected [%d]", len(keys), size)
	}

	// Retrieve stored observation contents for a sample msg
	om := createObservationMetaData(1, 501, 1001, 2501)
	if _, err := store.GetObservations(om); err != nil {
		t.Errorf("got error [%v], expected valid list of observations", err)
	}

	// Retrieve stored observation contents for a key with different msgs
	om = createObservationMetaData(bucketIndex, 500+bucketIndex, 1000+bucketIndex, 2500+bucketIndex)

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
	} else if obValsLen != len(obVals) {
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

	// Get list of keys after deletion
	if keys, _ := store.GetKeys(); len(keys) == 0 {
		t.Errorf("got empty list, expecting valid keys")
	} else if len(keys) != size-1 {
		t.Errorf("got [%d] keys, expected [%d]", len(keys), size-1)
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

	// Check that all 100 keys are saved correctly.
	lookupAndVerify := func(store *MemStore, index int, t *testing.T) {
		om := createObservationMetaData(index, 500+index, 1000+index, 2500+index)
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
		om := createObservationMetaData(index, 500+index, 1000+index, 2500+index)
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

	// Retrieve stored observation contents for oneof the deleted keys
	deletedIndex := 14
	om := createObservationMetaData(deletedIndex, 500+deletedIndex, 1000+deletedIndex, 2500+deletedIndex)
	if _, err := store.GetObservations(om); err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
		t.Errorf("got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
	}

	// Verify count of saved keys after concurrent deletion
	if keys, _ := store.GetKeys(); len(keys) != 95 {
		t.Errorf("got [%d] keys, expected [95]", len(keys))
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
		testObVals[1] = append(testObVals[1], createRandomObservationVal())
	}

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
