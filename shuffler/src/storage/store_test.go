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
	"strings"
	"testing"
	"time"

	shufflerpb "cobalt"
)

// TestStore is a test interface for validating Store operations.
type TestStore struct {
	store Store
}

// TestGetDayIndexUtc tests the utility function that computes day index for the
// stored observation.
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

// TestNewObservationVal verifies the constructor that builds |ObservationVal|.
func TestNewObservationVal(t *testing.T) {
	eMsg := &shufflerpb.EncryptedMessage{
		Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
		PubKey:     "analyzer_pub_key",
		Ciphertext: []byte("ciphertext"),
	}
	testDayIndex := uint32(17201)
	val := NewObservationVal(eMsg, "test", testDayIndex)
	if val == nil {
		t.Error("got empty ObservationVal")
	}

	// test arrival day index
	if val.ArrivalDayIndex != testDayIndex {
		t.Errorf("got day_index [%d], want day_index [%d]", val.ArrivalDayIndex, testDayIndex)
	}

	// test encrypted message
	if !reflect.DeepEqual(eMsg, val.EncryptedObservation) {
		t.Errorf("got encrypted_message [%v], want encrypted_message [%v]", val.EncryptedObservation, eMsg)
	}

	// test id
	if val.Id != "test" {
		t.Errorf("got id [%v], want id [%v]", val.Id, "test")
	}

	// test empty Id
	val = NewObservationVal(eMsg, "", 2)
	if val.Id != "" {
		t.Errorf("got id [%v], want id []", val.Id)
	}
}

// doTestEmptyStore tests that the store is empty for new instances and the
// store is prepopulated with contents from existing db, if
// |initializeFromExistingDB| is set to true.
func (s *TestStore) doTestEmptyStore(t *testing.T, initializeFromExistingDB bool) {
	keys, err := s.store.GetKeys()
	if err != nil {
		t.Errorf("got keys [%v] with error: %v, expected empty list", keys, err)
	}
	if initializeFromExistingDB && len(keys) == 0 {
		t.Errorf("got keys [%v], expected non-empty set of keys on initialization", keys)
	}
}

// doTestAddAndGetObservations tests adding an observation and retrieving the
// same observation from the store.
func (s *TestStore) doTestAddAndGetObservations(t *testing.T) {
	const numMsgs = 5

	// Add an observation batch for a single metric
	om := NewObservationMetaData(501)
	batch := NewObservationBatchForMetadata(om, numMsgs)

	if err := s.store.AddAllObservations([]*shufflerpb.ObservationBatch{batch}, 10); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// Retrieve and validate stored observation contents
	if gotObVals, err := s.store.GetObservations(om); err != nil {
		t.Errorf("got error %v, expected atleast one observation", err)
	} else {
		if len(gotObVals) != numMsgs {
			t.Errorf("got [%d] observations, expected [%d] observations", len(gotObVals), numMsgs)
		}
	}
}

// doTestAddGetAndDeleteObservations tests insert, get and delete requests for
// multiple observations.
func (s *TestStore) doTestAddGetAndDeleteObservations(t *testing.T) {
	const size = 10

	// add observations for different metrics
	t.Log("Testing AddAllObservations api...")
	if err := s.store.AddAllObservations(MakeObservationBatches(size), GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// verify GetKeys
	t.Log("Testing GetKeys api...")
	if keys, err := s.store.GetKeys(); err != nil {
		t.Errorf("got error %v, expecting valid keys", err)
	} else if len(keys) != size {
		t.Errorf("got [%d] keys, expected [%d]", keys, size)
	}

	// verify each metadata bucket
	t.Log("Testing GetObservations api...")
	for i := 1; i <= size; i++ {
		om := NewObservationMetaData(i)

		var obValsLen int
		var err error
		if obValsLen, err = s.store.GetNumObservations(om); err != nil {
			t.Errorf("got error [%v], expected multiple observations", err)
		} else {
			if obValsLen != i {
				t.Errorf("got [%d] ObservationVals, expected [%d] ObservationVal per metric", obValsLen, i)
			}
		}

		if obVals, err := s.store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected a non-zero list of observations", err)
		} else if obValsLen != len(obVals) {
			t.Errorf("got [%d] observations, expected [%d] observations", len(obVals), obValsLen)
		}
	}

	// Delete metric 6 and validate the key again
	t.Log("Testing DeleteAll api...")
	om := NewObservationMetaData(6)
	if err := s.store.DeleteAll(om); err != nil {
		t.Errorf("got error %v, expected successful deletion for metric [%v]", err, om)
	}

	// Retrieve stored observation contents for the deleted metric
	if obVals, err := s.store.GetObservations(om); len(obVals) != 0 {
		t.Errorf("got [%d] observations, expected [0]", len(obVals))
	} else if err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
		t.Errorf("got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
	}

	// Get list of keys after deletion
	if keys, _ := s.store.GetKeys(); len(keys) == 0 {
		t.Errorf("got empty list, expecting valid keys")
	} else if len(keys) != size-1 {
		t.Errorf("got [%d] keys, expected [%d]", len(keys), size-1)
	}

	// Delete half the observations for metric 8
	t.Log("Testing DeleteValues api...")
	om = NewObservationMetaData(8)

	// Retrieve stored observation contents before deletion for metric 8
	vals, err := s.store.GetObservations(om)
	if err != nil {
		t.Errorf("got error [%v], expected valid observations", err)
	}

	deleteObValSet := make(map[*shufflerpb.ObservationVal]struct{}, len(vals)/2)
	for k, obVal := range vals {
		if k/2 == 0 {
			deleteObValSet[obVal] = struct{}{}
		}
	}
	var deleteObVals []*shufflerpb.ObservationVal
	for k := range deleteObValSet {
		deleteObVals = append(deleteObVals, k)
	}

	t.Logf("Total ObVals: %d, deleted ObVals: %d for metric:%v", len(vals), len(deleteObVals), om)
	if err := s.store.DeleteValues(om, deleteObVals); err != nil {
		t.Errorf("got error %v, expected successful deletion of obVals for metric [%v]", err, om)
	}

	obValSizeAfterDeletion := len(vals) - len(deleteObValSet)

	// Retrieve stored observation contents after deletion for metric 8
	if obValsLen, err := s.store.GetNumObservations(om); err != nil {
		t.Errorf("got error [%v], expected multiple observations", err)
	} else if obValsLen != obValSizeAfterDeletion {
		t.Errorf("got [%d] ObservationVals, expected [%d] ObservationVals for metric [%v]", obValsLen, obValSizeAfterDeletion, om)
	}

	if obVals, err := s.store.GetObservations(om); err != nil {
		t.Errorf("got error [%v], expected a non-zero list of observations", err)
	} else if len(obVals) != obValSizeAfterDeletion {
		t.Errorf("got [%d] observations, expected [%d] observations after deletion of some ObVals", len(obVals), obValSizeAfterDeletion)
	} else {
		for _, val := range obVals {
			_, ok := deleteObValSet[val]
			if ok {
				t.Errorf("ObservationVal [%v] not deleted and still exists in the store.", val)
			}
		}
	}
}

// doTestShuffle tests that the store returns shuffled observations for each
// key.
func (s *TestStore) doTestShuffle(t *testing.T) {
	const size = 5

	// Add all observations
	batches := MakeObservationBatches(size)
	if err := s.store.AddAllObservations(batches, GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	eMsgMap := make(map[int][]*shufflerpb.EncryptedMessage)
	for i := 1; i <= size; i++ {
		eMsgMap[i] = batches[i-1].GetEncryptedObservation()
	}

	// start from index "2", as there is no shuffling required for bucket size "1"
	for i := 2; i <= size; i++ {
		om := NewObservationMetaData(i)

		if obVals, err := s.store.GetObservations(om); err != nil {
			t.Errorf("got error [%v], expected a non-zero list of observations", err)
		} else if len(obVals) != len(eMsgMap[i]) {
			t.Errorf("got [%d] observations, expected [%d] observations", len(obVals), len(eMsgMap[i]))
		} else {
			// extract emsgs from obVals
			shuffledEMsgs := make(map[int][]*shufflerpb.EncryptedMessage)
			for _, obVal := range obVals {
				shuffledEMsgs[i] = append(shuffledEMsgs[i], obVal.EncryptedObservation)
			}
			if reflect.DeepEqual(eMsgMap[i], shuffledEMsgs[i]) {
				// Check that basic shuffling occurred.
				t.Errorf("got [%v], want shuffled observations for [%v]", shuffledEMsgs[i], eMsgMap[i])
			}
		}
	}
}
