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
	if eMsg != val.EncryptedObservation {
		t.Errorf("got encrypted_message [%v], want encrypted_message [%v]", val.EncryptedObservation, eMsg)
	}

	// test id
	if val.Id != "test" {
		t.Errorf("got id [%v], want id [%v]", val.Id, "test")
	}
}

// doTestNumKeys tests if the total count of |ObservationMetadata| keys saved
// in store is equal to |expectedNumKeys|.
func doTestNumKeys(t *testing.T, store Store, expectedNumKeys int) {
	keys, err := store.GetKeys()
	if err != nil {
		t.Errorf("GetKeys: got keys [%v] with error: %v, expected empty list", keys, err)
	}

	if len(keys) != expectedNumKeys {
		t.Errorf("GetKeys: got keys [%v], expected [%v] keys on initialization", keys, expectedNumKeys)
	}
}

// doTestAddAndGetObservations tests adding multiple observations and retrieving
// the same observations back from the store.
func doTestAddAndGetObservations(t *testing.T, store Store) {
	const numMsgs = 5
	const arrivalDayIndex = 10

	// Add an observation batch for a single metric
	om := NewObservationMetaData(501)
	batch := NewObservationBatchForMetadata(om, numMsgs)

	if err := store.AddAllObservations([]*shufflerpb.ObservationBatch{batch},
		arrivalDayIndex); err != nil {
		t.Errorf("AddAllObservations: got error %v, expected success", err)
	}

	// Retrieve and validate stored observation contents
	if gotObVals, err := store.GetObservations(om); err != nil {
		t.Errorf("GetObservations: got error %v, expected atleast one observation", err)
	} else {
		if len(gotObVals) != numMsgs {
			t.Errorf("GetObservations: got [%d] observations, expected [%d] observations", len(gotObVals), numMsgs)
		}
		// TODO(ukode): check the contents as well.
	}
}

// doTestAddGetAndDeleteObservations tests insert, get and delete requests for
// multiple observations.
func doTestAddGetAndDeleteObservations(t *testing.T, store Store) {
	const numBatches = 10
	const arrivalDayIndex = 16

	// add observations for different metrics
	batches := MakeObservationBatches(numBatches)
	if err := store.AddAllObservations(batches, arrivalDayIndex); err != nil {
		t.Errorf("AddAllObservations: got error %v, expected success", err)
	}

	// verify GetKeys
	if keys, err := store.GetKeys(); err != nil {
		t.Errorf("GetKeys: got error %v, expecting valid keys", err)
	} else if len(keys) != numBatches {
		t.Errorf("GetKeys: got [%d] keys, expected [%d]", keys, numBatches)
	}

	// verify each metadata bucket
	for _, batch := range batches {
		om := batch.GetMetaData()
		numMsgs := len(batch.GetEncryptedObservation())
		var obValsLen int
		var err error
		if obValsLen, err = store.GetNumObservations(om); err != nil {
			t.Errorf("GetNumObservations: got error [%v], expected multiple observations", err)
		} else {
			if obValsLen != numMsgs {
				t.Errorf("GetNumObservations: got [%d] ObservationVals, expected [%d] ObservationVal per metric", obValsLen, numMsgs)
			}
		}

		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("GetObservations: got error [%v], expected a non-zero list of observations", err)
		} else if obValsLen != len(obVals) {
			t.Errorf("GetObservations: got [%d] observations, expected [%d] observations", len(obVals), obValsLen)
		}
	}

	// Delete metric 6 and validate the key again
	om := batches[5].GetMetaData()

	if err := store.DeleteAll(om); err != nil {
		t.Errorf("DeleteAll: got error %v, expected successful deletion for metric [%v]", err, om)
	}

	// Retrieve stored observation contents for the deleted metric
	if obValsLen, err := store.GetNumObservations(om); err == nil {
		t.Errorf("GetNumObservations after deletion: got [%d] observations, expected [key not found] error", obValsLen)
	} else {
		if obValsLen != 0 {
			t.Errorf("GetNumObservations after deletion: got [%d] ObservationVals, expected [0] ObservationVals", obValsLen)
		}
	}

	if obVals, err := store.GetObservations(om); len(obVals) != 0 {
		t.Errorf("GetObservations: got [%d] observations, expected [0]", len(obVals))
	} else if err != nil && !strings.Contains(err.Error(), "doesn't exist in data store.") {
		t.Errorf("GetObservations: got error [%v], expected error [Metric %v doesn't exist in data store.]", err, om)
	}

	// Get list of keys after deletion
	if keys, err := store.GetKeys(); err != nil {
		t.Errorf("GetKeys after deletion: got error: %v", err)
	} else if len(keys) != numBatches-1 {
		t.Errorf("GetKeys after deletion: got [%d] keys, expected [%d]", len(keys), numBatches-1)
	}

	// Delete half the observations for metric 8
	om = batches[7].GetMetaData()

	// Retrieve stored observation contents before deletion for metric 8
	vals, err := store.GetObservations(om)
	if err != nil {
		t.Errorf("GetObservations: got error [%v], expected valid observations", err)
	}

	deleteObVals := vals[0 : len(vals)/2]
	if err := store.DeleteValues(om, deleteObVals); err != nil {
		t.Errorf("DeleteValues: got error %v, expected successful deletion of obVals for metric [%v]", err, om)
	}

	// Retrieve stored observation contents after deletion for metric 8
	if obValsLen, err := store.GetNumObservations(om); err != nil {
		t.Errorf("GetNumObservations: got error: %v", err)
	} else if obValsLen != len(vals)/2 {
		t.Errorf("GetNumObservations: got [%d] ObservationVals, expected [%d] ObservationVals for metric [%v]", obValsLen, len(vals)/2, om)
	}

	if obVals, err := store.GetObservations(om); err != nil {
		t.Errorf("GetObservations: got error [%v], expected a non-zero list of observations", err)
	} else if len(obVals) != len(vals)/2 {
		t.Errorf("GetObservations: got [%d] observations, expected [%d] observations after deletion of some ObVals", len(obVals), len(vals)/2)
	} else {
		for _, val := range obVals {
			for _, deletedVal := range deleteObVals {
				if reflect.DeepEqual(val, deletedVal) {
					t.Errorf("ObservationVal [%v] not deleted and still exists in the store.", val)
					return
				}
			}
		}
	}
}

// doTestShuffle tests that the store returns shuffled observations for each
// key.
func doTestShuffle(t *testing.T, store Store) {
	const numBatches = 5
	const arrivalDayIndex = 10

	// Add all observations
	batches := MakeObservationBatches(numBatches)
	if err := store.AddAllObservations(batches, arrivalDayIndex); err != nil {
		t.Errorf("AddAllObservations: got error %v, expected success", err)
	}

	for _, batch := range batches {
		om := batch.GetMetaData()
		eMsgList := batch.GetEncryptedObservation()

		if obVals, err := store.GetObservations(om); err != nil {
			t.Errorf("GetObservations: got error [%v], expected a non-zero list of observations", err)
		} else if len(obVals) != len(eMsgList) {
			t.Errorf("GetObservations: got [%d] observations, expected [%d] observations", len(obVals), len(eMsgList))
		} else {
			if len(eMsgList) <= 3 {
				continue
			}

			// extract emsgs from obVals
			var shuffledEMsgs []*shufflerpb.EncryptedMessage
			for _, obVal := range obVals {
				shuffledEMsgs = append(shuffledEMsgs, obVal.EncryptedObservation)
			}
			// TODO(ukode): Revisit shuffling checks.
			if reflect.DeepEqual(eMsgList, shuffledEMsgs) {
				// Check that basic shuffling occurred.
				t.Errorf("got [%v], want shuffled observations for [%v]", shuffledEMsgs, eMsgList)
			}
		}
	}
}
