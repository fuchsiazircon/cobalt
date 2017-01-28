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
	"math/rand"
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

// createObservationMetaData constructs fake observation metadata for testing.
func createObservationMetaData(testID int) *shufflerpb.ObservationMetadata {
	id := uint32(testID)
	return &shufflerpb.ObservationMetadata{
		CustomerId: id,
		ProjectId:  id,
		MetricId:   id,
		DayIndex:   id,
	}
}

// createRandomObservationVal constructs a list of fake |ObservationVal| for
// testing.
func createRandomObservationVal(numMsgs int) []*shufflerpb.ObservationVal {
	var bytes = make([]byte, 20)
	rand.Read(bytes)

	var vals []*shufflerpb.ObservationVal
	for i := 0; i < numMsgs; i++ {
		r := rand.New(rand.NewSource(int64(time.Now().UnixNano())))
		r.Read(bytes)

		eMsg := &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     "analyzer_pub_key",
			Ciphertext: bytes,
		}

		vals = append(vals, NewObservationVal(eMsg, "suffix", 0))
	}

	return vals
}

func makeObservationBatchForMetadata(om *shufflerpb.ObservationMetadata, numMsgs int) []*shufflerpb.ObservationBatch {
	var bytes = make([]byte, 10)
	var batch []*shufflerpb.ObservationBatch

	// TODO(ukode): Return encrypted envelopes once PKE library is integrated.
	var eMsgList []*shufflerpb.EncryptedMessage
	for i := 0; i < numMsgs; i++ {
		r := rand.New(rand.NewSource(int64(time.Now().UnixNano())))
		r.Read(bytes)

		eMsgList = append(eMsgList, &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     "analyzer_pub_key",
			Ciphertext: bytes,
		})
	}

	batch = append(batch, &shufflerpb.ObservationBatch{
		MetaData:             om,
		EncryptedObservation: eMsgList,
	})
	return batch
}

// Generates a deterministic set of fake observations of size
// |numObservations|, where for each bucket "i", "i" additional observations
// are added to that bucket.
func makeHybridObservationBatch(numObservations int) []*shufflerpb.ObservationBatch {
	var bytes = make([]byte, 20)
	var batch []*shufflerpb.ObservationBatch

	// TODO(ukode): Return encrypted envelopes once PKE library is integrated.
	for i := 1; i <= numObservations; i++ {
		var eMsgList []*shufflerpb.EncryptedMessage
		for j := 0; j < i; j++ {
			r := rand.New(rand.NewSource(int64(time.Now().UnixNano())))
			r.Read(bytes)

			eMsgList = append(eMsgList, &shufflerpb.EncryptedMessage{
				Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
				PubKey:     "analyzer_pub_key",
				Ciphertext: bytes,
			})
		}

		batch = append(batch, &shufflerpb.ObservationBatch{
			MetaData:             createObservationMetaData(i),
			EncryptedObservation: eMsgList,
		})
	}

	return batch
}

// reset clears existing data and restarts data store in a fresh state.
func reset(t *testing.T, store Store, newInstance bool, destroyDB bool) {
	if err := store.ResetDBForTesting(newInstance, destroyDB); err != nil {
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
	store := s.store

	// Add an observation record
	om := createObservationMetaData(501)
	batch := makeObservationBatchForMetadata(om, 1)
	encObv := batch[0].GetEncryptedObservation()

	if err := store.AddAllObservations(batch, GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// Retrieve and validate stored observation contents
	if gotObVal, err := store.GetObservations(om); err != nil {
		t.Errorf("got error %v, expected atleast one observation", err)
	} else {
		if len(gotObVal) != 1 {
			t.Errorf("got multiple observations with size [%d], expected only one observation", len(gotObVal))
		}
		if !reflect.DeepEqual(gotObVal[0].EncryptedObservation, encObv[0]) {
			t.Errorf("Got response [%v], expected [%v]", gotObVal[0].EncryptedObservation, encObv[0])
		}
	}
}

// doTestAddGetAndDeleteObservations tests that the store correctly handles
// insert, get and delete requests for multiple observations.
func (s *TestStore) doTestAddGetAndDeleteObservations(t *testing.T) {
	const size = 10
	store := s.store

	// Add all observations in a batch
	if err := store.AddAllObservations(makeHybridObservationBatch(size), GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	// verify GetKeys
	if keys, err := store.GetKeys(); err != nil {
		t.Errorf("got error %v, expecting valid keys", err)
	} else if len(keys) != size {
		t.Errorf("got [%d] keys, expected [%d]", keys, size)
	}

	// verify each bucket
	for i := 1; i <= size; i++ {
		om := createObservationMetaData(i)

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
	om := createObservationMetaData(6)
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
		t.Errorf("got [%v] keys, expected [%d]", keys, size-1)
	}
}

// doTestShuffle tests that the store returns shuffled observations for each
// key.
func (s *TestStore) doTestShuffle(t *testing.T) {
	store := s.store
	const size = 5

	// Add all observations
	batch := makeHybridObservationBatch(size)
	if err := store.AddAllObservations(batch, GetDayIndexUtc(time.Now())); err != nil {
		t.Errorf("got error %v, expected success", err)
	}

	eMsgMap := make(map[int][]*shufflerpb.EncryptedMessage)
	for i := 1; i <= size; i++ {
		eMsgMap[i] = batch[i-1].GetEncryptedObservation()
	}

	// start from index "2", as there is no shuffling required for bucket size "1"
	for i := 2; i <= size; i++ {
		om := createObservationMetaData(i)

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
