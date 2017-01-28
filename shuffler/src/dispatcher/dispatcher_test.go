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

package dispatcher

import (
	"math/rand"
	"reflect"
	"testing"
	"time"

	shufflerpb "cobalt"
	"storage"
)

// createRandomObservationVal constructs fake |ObservationVal| for testing.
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

		vals = append(vals, storage.NewObservationVal(eMsg, "suffix", 0))
	}

	return vals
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

func createTestStore(numObservations int, useMemStore bool) (storage.Store, *shufflerpb.ObservationMetadata, []*shufflerpb.ObservationVal, error) {
	var store storage.Store
	var err error
	if useMemStore {
		store = storage.NewMemStore()
	} else {
		if store, err = storage.NewLevelDBStore("/tmp"); err != nil {
			return nil, nil, nil, err
		}

	}

	var bytes = make([]byte, 10)
	var batch []*shufflerpb.ObservationBatch

	om := createObservationMetaData(222)

	var eMsgList []*shufflerpb.EncryptedMessage
	currentDayIndex := storage.GetDayIndexUtc(time.Now())
	dayIndexRange := []uint32{
		currentDayIndex - 1,
		currentDayIndex - 2,
		currentDayIndex - 3,
		currentDayIndex - 4}
	for _, dayIndex := range dayIndexRange {
		for i := 0; i < (numObservations / 4); i++ {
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

		if err = store.AddAllObservations(batch, dayIndex); err != nil {
			return nil, nil, nil, err
		}
		eMsgList = nil
		batch = nil
	}

	obVals, err := store.GetObservations(om)
	if err != nil {
		return nil, nil, nil, err
	}
	return store, om, obVals, nil
}

func TestReadyToDispatch(t *testing.T) {
	now := time.Now()

	// Dispatch frequency set to 0, always dispatch!
	if !readyToDispatch(0, &now) {
		t.Errorf("No interval specified, dispatch should always happen!")
	}

	// Dispatch frequency set to 1 hour, dispatch attempt should fail and last
	// timestamp must not be updated.
	if readyToDispatch(1, &now) {
		t.Errorf("Dispatch attempt must fail, as there is one dispatch attempt in the last 1 hour.")
	}

	// Set the dispatch frequency to 1 hour, and validate that readyToDispatch
	// returns true as the elapsed time is greater than 1 hour.
	oneDayAgo := time.Unix(now.Unix()-(60*60*24*1), 0)
	if !readyToDispatch(1, &oneDayAgo) {
		t.Errorf("Dispatch attempt must succeed, as the last dispatch attempt happened more than an hour ago.")
	}

	// Assert that last timestamp has been modified to the current time.
	if uint32(now.Sub(oneDayAgo).Hours()) != 0 {
		t.Errorf("Last dispatch timestamp must be updated to current time.")
	}

	// Dispatch frequency set to 0, always dispatch!
	if !readyToDispatch(0, &now) {
		t.Errorf("No interval specified, multiple dispatch events can happen within the same hour!")
	}
}

func TestGetObservationBatchChunk(t *testing.T) {
	dayIndex := storage.GetDayIndexUtc(time.Now())
	key := &shufflerpb.ObservationMetadata{
		CustomerId: uint32(1),
		ProjectId:  uint32(11),
		MetricId:   uint32(111),
		DayIndex:   dayIndex,
	}
	obVals := createRandomObservationVal(30)

	// Retrieve a chunk of size 5 and assert the starting msg and the size of the
	// batch returned.
	chunkSize := 5
	obBatch := getObservationBatchChunk(key, obVals, 5, 10)
	encMsgList := obBatch.EncryptedObservation
	if len(encMsgList) != chunkSize {
		t.Errorf("Got chunk of size [%v], expected [%d]", len(encMsgList), chunkSize)
	}

	if !reflect.DeepEqual(encMsgList[0], obVals[5].EncryptedObservation) {
		t.Errorf("Got [%v], expected [%v]", encMsgList[0], obVals[5].EncryptedObservation)
	}

	obBatch = getObservationBatchChunk(key, obVals, 27, 32)
	encMsgList = obBatch.EncryptedObservation
	if len(encMsgList) != 3 {
		t.Errorf("Got chunk size [%v], expected chunk size [3]", len(encMsgList))
		return
	}

	if !reflect.DeepEqual(encMsgList[0], obVals[27].EncryptedObservation) {
		t.Errorf("Got [%v], expected [%v]", encMsgList[0], obVals[27].EncryptedObservation)
	}
}

func TestUpdateObservations(t *testing.T) {
	t.Log("Testing dispatch for persistent store...")
	doTestUpdateObservations(t, false)
	t.Log("Testing dispatch for memstore...")
	doTestUpdateObservations(t, true)
}

func doTestUpdateObservations(t *testing.T, useMemStore bool) {
	const num = 40
	store, key, obVals, err := createTestStore(num, useMemStore)
	if err != nil {
		t.Fatalf("got error [%v] in test store setup", err)
	}

	var obValsLen int
	if obValsLen, err = store.GetNumObservations(key); err != nil {
		t.Errorf("got error [%v], expected multiple observations", err)
	} else {
		if obValsLen != len(obVals) {
			t.Errorf("got [%d] ObservationVals, expected [%d] ObservationVal", obValsLen, len(obVals))
		}
	}

	// dispose off any older messages that have a dayIndex less than "2". This
	// list will contain exactly half the observations that are saved in the
	// store.
	err = updateObservations(store, key, obVals, uint32(2))
	if err != nil {
		t.Errorf("Expected successful update, got error [%v]", err)
	}

	if obValsLen, err = store.GetNumObservations(key); err != nil {
		t.Errorf("got error [%v], expected [%d] observations", err, num/2)
	} else {
		if obValsLen != num/2 {
			t.Errorf("got [%d] ObservationVals, expected [%d] filtered ObservationVals after disposing older observations", obValsLen, num/2)
		}
	}

	// reset store
	if err := store.ResetDBForTesting(false, true); err != nil {
		t.Fatalf("Unable to reset store: %v", err)
	}
}

// This is a fake Analyzer object that just caches the Observations in the order
// they are received. This lets us verify the output of the dispatcher.
type MockAnalyzer struct {
	obBatch []*shufflerpb.ObservationBatch
	numSent int
}

func (a *MockAnalyzer) send(obBatch *shufflerpb.ObservationBatch) error {
	a.numSent++
	a.obBatch = append(a.obBatch, obBatch)
	return nil
}

func TestDispatchInBatches(t *testing.T) {
	t.Log("Testing dispatch in batches for memstore...")
	doTestDispatchInBatches(t, true) // use in memory store
	t.Log("Testing dispatch in batches for persistent store...")
	doTestDispatchInBatches(t, false) // use leveldb store
}

func doTestDispatchInBatches(t *testing.T, useMemStore bool) {
	// testconfig for immediate dispatch for smaller batches
	testConfig := &shufflerpb.ShufflerConfig{}
	testConfig.GlobalConfig = &shufflerpb.Policy{
		FrequencyInHours: 0,
		PObservationDrop: 0.0,
		Threshold:        0,
		AnalyzerUrl:      "localhost",
		DisposalAgeDays:  9999999,
	}

	const num = 40
	analyzer := MockAnalyzer{numSent: 0}

	// Generate test store with |num| entries
	store, key, obVals, err := createTestStore(num, useMemStore)
	if err != nil {
		t.Fatalf("got error [%v] in test store setup", err)
	}

	// Test dispatch for different batch sizes
	for _, batchSize := range []int{1, 10, 20, 40, 100} {
		if len(obVals) != num {
			t.Errorf("BatchSize: [%d], got observations [%v], expected [%v]", batchSize, len(obVals), num)
		}

		dispatchInternal(testConfig, store, batchSize, &analyzer)

		// check if all msgs are sent
		if num >= batchSize {
			if len(analyzer.obBatch) != num/batchSize {
				t.Errorf("BatchSize: [%d], unexpected number of observations dispatched, got [%v] expected [%v]", batchSize, len(analyzer.obBatch), num)
			}
		} else if len(analyzer.obBatch) != 1 {
			t.Errorf("BatchSize: [%d], expected all observations to be sent at once, got [%v] expected [1]", batchSize, len(analyzer.obBatch))
		}
		// check if the data is sent in batches based on batchSize
		if num >= batchSize {
			if analyzer.numSent != num/batchSize {
				t.Errorf("BatchSize: [%d], unexpected number of analyzer send calls, got [%d], want [%d]", batchSize, analyzer.numSent, num/batchSize)
			}
		} else if analyzer.numSent != 1 {
			t.Errorf("BatchSize: [%d], expected all observations to be sent at once, got [%d], want [1]", batchSize, analyzer.numSent)
		}
		// make sure that all sent msgs are deleted from the Shuffler datastore
		if obValsLen, err := store.GetNumObservations(key); err == nil || obValsLen > 0 {
			t.Errorf("BatchSize: [%d], got error [%v] and bucketSize [%d], expected empty observations in the store", batchSize, err, obValsLen)
		}
		analyzer.numSent = 0
		analyzer.obBatch = nil
	}

	// reset store
	if err := store.ResetDBForTesting(false, true); err != nil {
		t.Fatalf("Unable to reset store: %v", err)
	}
}

func TestThresholdBasedDispatch(t *testing.T) {
	t.Log("Testing dispatch using threshold for memstore...")
	doTestDispatchBasedOnThresholds(t, true) // use in memory store
	t.Log("Testing dispatch using threshold for persistent store...")
	doTestDispatchBasedOnThresholds(t, false) // use leveldb store
}

func doTestDispatchBasedOnThresholds(t *testing.T, useMemStore bool) {
	// testconfig for immediate dispatch for smaller batches
	testConfig := &shufflerpb.ShufflerConfig{}
	testConfig.GlobalConfig = &shufflerpb.Policy{
		FrequencyInHours: 0,
		PObservationDrop: 0.0,
		Threshold:        0,
		AnalyzerUrl:      "localhost",
		DisposalAgeDays:  9999999,
	}

	const num = 40
	analyzer := MockAnalyzer{numSent: 0}

	// Regenerate test store with |num| entries for threshold checks
	store, key, obVals, err := createTestStore(num, useMemStore)
	if err != nil {
		t.Fatalf("got error [%v] in test store setup", err)
	}

	// Test dispatch for different thresholds
	batchSize := num
	for _, threshold := range []int{1, 10, 20, 40, 80, 100} {
		testConfig.GlobalConfig.Threshold = uint32(threshold)

		if len(obVals) != num {
			t.Errorf("Threshold: [%d], got observations [%v], expected [%v]", threshold, len(obVals), num)
		}

		dispatchInternal(testConfig, store, batchSize, &analyzer)

		if num < threshold {
			if analyzer.numSent != 0 {
				t.Errorf("Threshold: [%d], unexpected number of analyzer send calls, got [%d], want [0]", threshold, analyzer.numSent)
			}
		} else {
			// check if all msgs are sent
			if len(analyzer.obBatch) != 1 {
				t.Errorf("Threshold: [%d], unexpected number of observations dispatched, got [%v] expected [1]", threshold, len(analyzer.obBatch))
			}

			// make sure that all sent msgs are deleted from the Shuffler datastore
			if obValsLen, err := store.GetNumObservations(key); err == nil || obValsLen > 0 {
				t.Errorf("Threshold: [%d], got error [%v] and bucketSize [%d], expected empty observations in the store", threshold, err, obValsLen)
			}
		}
		analyzer.numSent = 0
		analyzer.obBatch = nil
	}

	// reset store
	if err := store.ResetDBForTesting(false, true); err != nil {
		t.Fatalf("Unable to reset store: %v", err)
	}
}
