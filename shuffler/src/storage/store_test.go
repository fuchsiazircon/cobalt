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
	"time"

	"github.com/golang/protobuf/proto"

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

// checkNumKeys tests if the total count of ObservationMetadata keys saved in
// store is equal to |expectedNumKeys|.
func checkNumKeys(t *testing.T, store Store, expectedNumKeys int) {
	if store == nil {
		panic("store is nil")
	}
	keys, err := store.GetKeys()
	if err != nil {
		t.Errorf("GetKeys: got keys [%v] with error: %v, expected empty list", keys, err)
	}

	if len(keys) != expectedNumKeys {
		t.Errorf("GetKeys: got [%d] keys, expected [%d] keys", keys, expectedNumKeys)
	}
}

// checkNumObservations tests if the total count of observations returned by
// GetNumObservations() call for a given ObservationMetadata |om| key is equal
// to |expectedNumObs|.
func checkNumObservations(t *testing.T, store Store, om *shufflerpb.ObservationMetadata, expectedNumObs int) {
	if store == nil {
		panic("store is nil")
	}
	if om == nil {
		panic("Metadata is nil")
	}

	if obValsLen, err := store.GetNumObservations(om); err != nil {
		t.Errorf("GetNumObservations: got error [%v] for metadata [%v]", err, om)
	} else if obValsLen != expectedNumObs {
		t.Errorf("GetNumObservations: got [%d] ObservationVals, expected [%d] ObservationVals per metadata [%v]", obValsLen, expectedNumObs, om)
	}
}

// checkObservations tests if the total count of observations returned by
// GetObservations() for a given ObservationMetadata |om| key is equal to
// |expectedNumObs|, and returns the fetched list of |ObservationVal|s.
func checkObservations(t *testing.T, store Store, om *shufflerpb.ObservationMetadata, expectedNumObs int) []*shufflerpb.ObservationVal {
	if store == nil {
		panic("store is nil")
	}
	if om == nil {
		panic("Metadata is nil")
	}

	gotObVals, err := store.GetObservations(om)
	if err != nil {
		t.Errorf("GetObservations: got error %v for metadata [%v]", err, om)
	}

	if len(gotObVals) != expectedNumObs {
		t.Errorf("GetObservations: got [%d] observations, expected [%d] observations for metadata [%v]", len(gotObVals), expectedNumObs, om)
	}

	return gotObVals
}

// checkGetObservations tests if the observations fethced from store for a given
// ObservationMetadata |om| key are valid. Observations are deemed valid if and
// only if:
// - The total count of observations returned by GetObservations() is equal to
//   |expectedNumObs|, and
// - The contents of stored |EncryptedMessages|s match with the given
//   |expectedEncMsgs| list.
func checkGetObservations(t *testing.T, store Store, om *shufflerpb.ObservationMetadata, expectedNumObs int, expectedEncMsgs []*shufflerpb.EncryptedMessage) {
	gotObVals := checkObservations(t, store, om, expectedNumObs)
	if gotObVals == nil && expectedNumObs != 0 {
		t.Errorf("GetObservations() call failed for key: [%v]", om)
		return
	}

	gotEMsgSet := make(map[string]bool, len(gotObVals))
	for _, obVal := range gotObVals {
		gotEMsgSet[proto.CompactTextString(obVal.EncryptedObservation)] = true
	}

	for _, eMsg := range expectedEncMsgs {
		_, ok := gotEMsgSet[proto.CompactTextString(eMsg)]
		if !ok {
			t.Errorf("got [%v], expected encrypted message [%v] for metadata [%v] to be present in the resultset", gotEMsgSet, eMsg, om)
			return
		}
	}
}

// checkDeleteObservations tests if the observations fetched from store for a
// given ObservationMetadata |om| key are valid after a successful
// DeleteValues() call, if and only if:
// - The total count of observations returned by GetObservations() is equal to
//   |expectedNumObs|, and
// - The fetched observations doesn't contain any ObservationVal from the
//   |expectedDeleteVals| list.
func checkDeleteObservations(t *testing.T, store Store, om *shufflerpb.ObservationMetadata, expectedNumObs int, expectedDeleteVals []*shufflerpb.ObservationVal) {
	gotObVals := checkObservations(t, store, om, expectedNumObs)
	if gotObVals == nil && expectedNumObs != 0 {
		t.Errorf("GetObservations() call failed for key: [%v]", om)
		return
	}

	for _, obVal := range expectedDeleteVals {
		for _, gotObVal := range gotObVals {
			if obVal.Id == gotObVal.Id {
				t.Errorf("Observation val [%v] still exists after delete() call for metadata [%v] with vals: [%v]", obVal, om, gotObVals)
				return
			}
		}
	}
}

// doTestAddAndGetObservations tests the Store methods AddAllObservations and
// GetObservations.
func doTestAddAndGetObservations(t *testing.T, store Store) {
	const numMsgs = 5
	const arrivalDayIndex = 10

	// Add a single ObservationBatch
	om := NewObservationMetaData(501)
	batch := NewObservationBatchForMetadata(om, numMsgs)

	if err := store.AddAllObservations([]*shufflerpb.ObservationBatch{batch},
		arrivalDayIndex); err != nil {
		t.Errorf("AddAllObservations: got error %v, expected success", err)
	}

	// Retrieve and validate stored observation contents
	checkGetObservations(t, store, om, numMsgs, batch.GetEncryptedObservation())
}

// doTestAddGetAndDeleteObservations tests the Store methods
// AddAllObservations, GetObservations, GetNumObservations, GetKeys and
// DeleteValues.
func doTestAddGetAndDeleteObservations(t *testing.T, store Store) {
	const numBatches = 10
	const arrivalDayIndex = 16

	// add observations for different metrics
	batches := MakeObservationBatches(numBatches)
	if err := store.AddAllObservations(batches, arrivalDayIndex); err != nil {
		t.Errorf("AddAllObservations: got error %v, expected success", err)
	}

	// verify all keys
	checkNumKeys(t, store, numBatches)

	// verify each metadata bucket
	for _, batch := range batches {
		om := batch.GetMetaData()
		encMsgList := batch.GetEncryptedObservation()
		checkNumObservations(t, store, om, len(encMsgList))

		checkGetObservations(t, store, om, len(encMsgList), encMsgList)
	}

	// Delete half the observations for metric 8
	om := batches[7].GetMetaData()

	// Retrieve stored observation contents before deletion for metric 8
	vals, err := store.GetObservations(om)
	if err != nil {
		t.Errorf("GetObservations: got error [%v], expected valid observations", err)
	}

	deleteObVals := vals[0 : len(vals)/2]
	if err := store.DeleteValues(om, deleteObVals); err != nil {
		t.Errorf("DeleteValues: got error %v, expected successful deletion of obVals for metadata [%v]", err, om)
	}

	numValsAfterDeletion := len(vals) - len(deleteObVals)

	// Retrieve stored observation contents after deletion for metric 8
	checkNumObservations(t, store, om, numValsAfterDeletion)
	checkDeleteObservations(t, store, om, numValsAfterDeletion, deleteObVals)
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
