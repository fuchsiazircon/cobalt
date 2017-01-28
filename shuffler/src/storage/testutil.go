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

// Testutil.go implements common functionality used in testing both MemStore and
// PersistentStore interfaces.

package storage

import (
	"fmt"
	"reflect"
	"strconv"
	"strings"
	"testing"
	"time"

	shufflerpb "cobalt"
	"util"
)

var r = util.NewDeterministicRandom(int64(1))

// TestStore is a test interface for validating Store operations.
type TestStore struct {
	store Store
}

// CreateObservationMetaData constructs fake observation metadata for testing.
func CreateObservationMetaData(testID int) *shufflerpb.ObservationMetadata {
	id := uint32(testID)
	return &shufflerpb.ObservationMetadata{
		CustomerId: id,
		ProjectId:  id,
		MetricId:   id,
		DayIndex:   id,
	}
}

// CreateRandomObservationVals constructs a list of fake |ObservationVal|s for
// testing.
func CreateRandomObservationVals(numMsgs int) []*shufflerpb.ObservationVal {
	var vals []*shufflerpb.ObservationVal
	eMsgList := MakeRandomEncryptedMsgs(numMsgs)
	for i := 0; i < numMsgs; i++ {
		vals = append(vals, NewObservationVal(eMsgList[i], strconv.Itoa(i), 0))
	}

	return vals
}

// MakeRandomEncryptedMsgs returns a list of random |EncryptedMessages| using
// the default Scheme and Analyzer's public key hash.
func MakeRandomEncryptedMsgs(numMsgs int) []*shufflerpb.EncryptedMessage {
	var eMsgList []*shufflerpb.EncryptedMessage
	for i := 0; i < numMsgs; i++ {
		bytes, _ := r.RandomBytes(10)
		fmt.Printf("Random bytes: %v\n\n", string(bytes))

		eMsgList = append(eMsgList, &shufflerpb.EncryptedMessage{
			Ciphertext: bytes,
		})
	}
	return eMsgList
}

// MakeObservationBatchForMetadata creates a random |ObservationBatch| for the
// given metadata |om|.
func MakeObservationBatchForMetadata(om *shufflerpb.ObservationMetadata, numMsgs int) []*shufflerpb.ObservationBatch {
	var batch []*shufflerpb.ObservationBatch
	batch = append(batch, &shufflerpb.ObservationBatch{
		MetaData:             om,
		EncryptedObservation: MakeRandomEncryptedMsgs(numMsgs),
	})
	return batch
}

// MakeHybridObservationBatch generates a deterministic set of fake
// observations of size |numObservations|, where for each bucket "i", "i"
// additional observations are added to that bucket.
func MakeHybridObservationBatch(numObservations int) []*shufflerpb.ObservationBatch {
	var batch []*shufflerpb.ObservationBatch
	for i := 1; i <= numObservations; i++ {
		batch = append(batch, &shufflerpb.ObservationBatch{
			MetaData:             CreateObservationMetaData(i),
			EncryptedObservation: MakeRandomEncryptedMsgs(i),
		})
	}

	return batch
}

// reset clears existing data and restarts data store in a fresh state.
func reset(t *testing.T, store Store, newInstance bool, destroyDB bool) {
	if err := ResetStoreForTesting(store, newInstance, destroyDB); err != nil {
		t.Fatalf("Unable to reset store: %v", err)
	}
}

// doTestEmptyStore tests that the store is empty.
func (s *TestStore) doTestEmptyStore(t *testing.T, isInitialized bool) {
	keys, err := s.store.GetKeys()
	if err != nil {
		t.Errorf("got keys [%v] with error: %v, expected empty list", keys, err)
	}
	if isInitialized && len(keys) == 0 {
		t.Errorf("got keys [%v], expected non-empty set of keys on initialization", keys)
	}
}

// doTestAddAndGetObservations tests adding an observation and retrieving the
// same observation from the store.
func (s *TestStore) doTestAddAndGetObservations(t *testing.T) {
	const numMsgs = 5
	store := s.store

	// Add an observation record
	om := CreateObservationMetaData(501)
	batch := MakeObservationBatchForMetadata(om, numMsgs)

	if err := store.AddAllObservations(batch, GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// Retrieve and validate stored observation contents
	if gotObVals, err := store.GetObservations(om); err != nil {
		t.Errorf("got error %v, expected atleast one observation", err)
	} else {
		if len(gotObVals) != numMsgs {
			t.Errorf("got multiple observations with size [%d], expected only one observation", len(gotObVals))
		}
		for i := 0; i < len(gotObVals); i++ {
			if !reflect.DeepEqual(gotObVals[i].EncryptedObservation, batch[0].GetEncryptedObservation()[i]) {
				t.Errorf("Got response [%v], expected [%v]", gotObVals[i].EncryptedObservation, batch[0].GetEncryptedObservation()[i])
			}
		}
	}
}

// doTestAddGetAndDeleteObservations tests that the store correctly handles
// insert, get and delete requests for multiple observations.
func (s *TestStore) doTestAddGetAndDeleteObservations(t *testing.T) {
	const size = 10
	store := s.store

	// Add all observations in a batch
	t.Log("Testing AddAllObservations api...")
	if err := store.AddAllObservations(MakeHybridObservationBatch(size), GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// verify GetKeys
	t.Log("Testing GetKeys api...")
	if keys, err := store.GetKeys(); err != nil {
		t.Errorf("got error %v, expecting valid keys", err)
	} else if len(keys) != size {
		t.Errorf("got [%d] keys, expected [%d]", keys, size)
	}

	// verify each bucket
	t.Log("Testing GetObservations api...")
	for i := 1; i <= size; i++ {
		om := CreateObservationMetaData(i)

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

	// Delete metric 6 and validate the key again
	t.Log("Testing DeleteAll api...")
	om := CreateObservationMetaData(6)
	if err := store.DeleteAll(om); err != nil {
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
		t.Errorf("got [%v] keys, expected [%d]", keys, size-1)
	}

	// Delete half the observations for metric 8
	t.Log("Testing DeleteValues api...")
	om = CreateObservationMetaData(8)

	// Retrieve stored observation contents before deletion for metric 8
	vals, err := store.GetObservations(om)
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
	if err := store.DeleteValues(om, deleteObVals); err != nil {
		t.Errorf("got error %v, expected successful deletion of obVals for metric [%v]", err, om)
	}

	obValSizeAfterDeletion := len(vals) - len(deleteObValSet)

	// Retrieve stored observation contents after deletion for metric 8
	if obValsLen, err := store.GetNumObservations(om); err != nil {
		t.Errorf("got error [%v], expected multiple observations", err)
	} else if obValsLen != obValSizeAfterDeletion {
		t.Errorf("got [%d] ObservationVals, expected [%d] ObservationVals for metric [%v]", obValsLen, obValSizeAfterDeletion, om)
	}

	if obVals, err := store.GetObservations(om); err != nil {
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
	store := s.store
	const size = 5

	// Add all observations
	batch := MakeHybridObservationBatch(size)
	if err := store.AddAllObservations(batch, GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	eMsgMap := make(map[int][]*shufflerpb.EncryptedMessage)
	for i := 1; i <= size; i++ {
		eMsgMap[i] = batch[i-1].GetEncryptedObservation()
	}

	// start from index "2", as there is no shuffling required for bucket size "1"
	for i := 2; i <= size; i++ {
		om := CreateObservationMetaData(i)

		if obVals, err := store.GetObservations(om); err != nil {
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
