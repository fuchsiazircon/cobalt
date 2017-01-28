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
	"fmt"
	"math/rand"
	"os"
	"reflect"
	"strings"
	"sync"
	"testing"
	"time"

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
// datastore layer. Here "i" is used as the customer, project and metric ID and
// as the day index.
func createAndInsertObservation(store Store, i int, t *testing.T) {
	if err := store.AddObservation(
		createObservationMetaData(i, i, i, i),
		createRandomObservationVal()); err != nil {
		t.Errorf("got error %v, expected success", err)
	}
}

// reset deletes the database handles after the test is performed.
func reset() {
	os.RemoveAll("/tmp/shuffler_db")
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
	s.doTestAddAndGetObservations(t)
	s.doTestAddGetAndDeleteObservations(t)
	s.doTestShuffle(t)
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
	s.doTestAddAndGetObservations(t)
	reset()
	s.doTestAddGetAndDeleteObservations(t)
	reset()
	s.doTestShuffle(t)
}

// doTestEmptyStore tests that the store is empty.
func (s *TestStore) doTestEmptyStore(t *testing.T) {
	if keys, err := s.store.GetKeys(); len(keys) != 0 || err != nil {
		t.Errorf("got response %v with error %v, expected empty list", err, keys)
	}
}

// doTestAddAndGetObservations tests adding and retrieving the same observation
// from the store.
func (s *TestStore) doTestAddAndGetObservations(t *testing.T) {
	store := s.store

	// Add an observation record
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
}

// doTestAddGetAndDeleteObservations tests that the store correctly handles
// insert, get and delete requests for multiple observations.
func (s *TestStore) doTestAddGetAndDeleteObservations(t *testing.T) {
	store := s.store
	const size = 3

	// Generates a deterministic set of 100 fake observations, where for each
	// bucket "i", "i" additional observations are added to that bucket.
	for i := 1; i <= size; i++ {
		for j := 1; j <= i; j++ {
			createAndInsertObservation(store, i, t)
			fmt.Printf("Adding %d....\n", i)
		}
	}

	// verify GetKeys
	if keys, err := store.GetKeys(); err != nil {
		t.Errorf("got error %v, expecting valid keys", err)
	} else if len(keys) != size {
		//t.Errorf("got [%d] keys, expected [%d]", len(keys), size)
		t.Errorf("got [%v] keys, expected [%d]", keys, size)
	}

	// verify each bucket size
	for i := 1; i <= size; i++ {
		om := createObservationMetaData(i, i, i, i)

		var obValsLen int
		var err error
		if obValsLen, err = store.GetNumObservations(om); err != nil {
			t.Errorf("got error [%v], expected multiple observations", err)
		} else {
			if obValsLen != i {
				t.Errorf("got [%d] ObservationVals, expected [%d] ObservationVal per metric", obValsLen, i)
			}
		}

		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected a non-zero list of observations", err)
		} else if obValsLen != len(obVals) {
			t.Errorf("got [%d] observations, expected [%d] observations", len(obVals), obValsLen)
		}
	}

	// Delete metric 6 and validate the contents
	om := createObservationMetaData(6, 6, 6, 6)
	if err := store.EraseAll(om); err != nil {
		t.Errorf("got error %v, expected successful deletion for metric [%v]", err, om)
	}

	// Retrieve stored observation contents for the deleted metric
	if obVals, err := store.GetObservations(om); len(obVals) != 0 {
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

// doTestShuffle tests that the store returns shuffled observations for each
// key.
func (s *TestStore) doTestShuffle(t *testing.T) {
	store := s.store
	const size = 5

	// Generates a deterministic set of fake observations, where for each
	// bucket "i", "i" additional observations are added to that bucket.
	var obValsMap map[int][]*shufflerpb.ObservationVal
	obValsMap = make(map[int][]*shufflerpb.ObservationVal)
	for i := 1; i <= size; i++ {
		for j := 1; j <= i; j++ {
			val := createRandomObservationVal()
			obValsMap[i] = append(obValsMap[i], val)
			if err := store.AddObservation(
				createObservationMetaData(i, i, i, i),
				val); err != nil {
				t.Errorf("got error %v, expected success", err)
			}
		}
	}

	// start from index "2", as there is no shuffling required for bucket size "1"
	for i := 2; i <= size; i++ {
		om := createObservationMetaData(i, i, i, i)

		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected a non-zero list of observations", err)
		} else if len(obVals) != len(obValsMap[i]) {
			t.Errorf("got [%d] observations, expected [%d] observations", len(obVals), len(obValsMap[i]))
		} else if reflect.DeepEqual(obValsMap[i], obVals) {
			// Check that basic shuffling occurred.
			t.Errorf("got [%v], want shuffled observations for [%v]", obVals, obValsMap[i])
		}
	}
}

// TestMemStoreConcurrency tests that the MemStore correctly handles multiple
// goroutines accessing the same DB instance.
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

	// Retrieve stored observation contents for one of the deleted keys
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

// TestMemStoreShuffle adds a unit test for Memstore shuffle.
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

// TestGetDayIndexUtc tests the utility function that computes day index of the
// observation.
func TestGetDayIndexUtc(t *testing.T) {
	// test against difference in days
	for i := 1; i <= 32; i++ {
		testTime := time.Date(1970, time.January, i, 0, 0, 0, 0, time.UTC)
		di := GetDayIndexUtc(testTime)
		if int(di) != i-1 {
			t.Errorf("got day index [%d], want day index [%d]", di, i-1)
		}
	}

	// test against difference in hours
	for i := 1; i <= 25; i++ {
		testTime := time.Date(1970, time.January, 3, i, 0, 0, 0, time.UTC)
		di := GetDayIndexUtc(testTime)
		if i < 24 && di != uint32(2) {
			t.Errorf("got day index [%d] for i:%d, want day index [2]", di, i)
		}
		if i > 24 && di != uint32(3) { // spills into next day
			t.Errorf("got day index [%d] for i:%d, want day index [3]", di, i)
		}
	}

	// test against difference in mins
	for i := 1; i <= 128; i++ {
		testTime := time.Date(1970, time.January, 3, 0, i, 0, 0, time.UTC)
		di := GetDayIndexUtc(testTime)
		if di != uint32(2) {
			t.Errorf("got day index [%d] for time:%v, want day index [%d]", di, testTime, 2)
		}
	}

	// test against difference in secs
	for i := 0; i <= 86450; i += 3600 {
		testTime := time.Date(1970, time.January, 3, 0, 0, i, 0, time.UTC)
		di := GetDayIndexUtc(testTime)
		if i < 86400 && di != uint32(2) {
			t.Errorf("got day index [%d] for time:%v, want day index [%d]", di, testTime, 2)
		} else if i >= 86400 && di != uint32(3) { // spills into next day
			t.Errorf("got day index [%d] for time:%v, want day index [%d]", di, testTime, 3)
		}
	}

	// test against leap years. In this example, there are 2 leap years in between
	// 1970 and 1980 which accounts for 2 extra days in dayIndex.
	testTime := time.Date(1980, time.January, 1, 0, 0, 0, 0, time.UTC)
	di := GetDayIndexUtc(testTime)
	if di != 3652 {
		t.Errorf("got day index [%d] for time:%v, want day index [3652]", di, testTime)
	}
}
