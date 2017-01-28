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
	"strconv"

	shufflerpb "cobalt"
	"util"
)

var r = util.NewDeterministicRandom(int64(1))

// NewObservationMetaData constructs fake observation metadata for testing.
func NewObservationMetaData(testID int) *shufflerpb.ObservationMetadata {
	id := uint32(testID)
	return &shufflerpb.ObservationMetadata{
		CustomerId: id,
		ProjectId:  id,
		MetricId:   id,
		DayIndex:   id,
	}
}

// MakeRandomObservationVals constructs a list of fake |ObservationVal|s for
// testing.
func MakeRandomObservationVals(numMsgs int) []*shufflerpb.ObservationVal {
	var vals []*shufflerpb.ObservationVal
	eMsgList := MakeRandomEncryptedMsgs(numMsgs)
	for i := 0; i < numMsgs; i++ {
		vals = append(vals, NewObservationVal(eMsgList[i], strconv.Itoa(i), 999))
	}

	return vals
}

// MakeRandomEncryptedMsgs returns a list of random |EncryptedMessages| using
// the default Scheme and Analyzer's public key hash.
func MakeRandomEncryptedMsgs(numMsgs int) []*shufflerpb.EncryptedMessage {
	var eMsgList []*shufflerpb.EncryptedMessage
	for i := 0; i < numMsgs; i++ {
		bytes, _ := r.RandomBytes(10)
		eMsgList = append(eMsgList, &shufflerpb.EncryptedMessage{
			Ciphertext: bytes,
		})
	}
	return eMsgList
}

// NewObservationBatchForMetadata creates a random |ObservationBatch| for the
// given metadata |om|.
func NewObservationBatchForMetadata(om *shufflerpb.ObservationMetadata, numMsgs int) *shufflerpb.ObservationBatch {
	return &shufflerpb.ObservationBatch{
		MetaData:             om,
		EncryptedObservation: MakeRandomEncryptedMsgs(numMsgs),
	}
}

// MakeObservationBatches generates a set of ObservationBatches of size
// |numBatches|. For each i, batch i will have an ObservationMetadata that uses
// i for all IDs and will contain i encrypted observations.
func MakeObservationBatches(numBatches int) []*shufflerpb.ObservationBatch {
	var batches []*shufflerpb.ObservationBatch
	for i := 1; i <= numBatches; i++ {
		batches = append(batches, NewObservationBatchForMetadata(NewObservationMetaData(i), i))
	}
	return batches
}

// ResetStoreForTesting clears any in-memory caches, and deletes all data
// in the store if |destroy| is true. For MemStore, data gets destroyed
// irrespective of the |destroy| value.
func ResetStoreForTesting(store Store, destroy bool) {
	switch s := store.(type) {
	case *MemStore:
		s.Reset()
	case *LevelDBStore:
		s.Reset(destroy)
	default:
		panic("unsupported store type")
	}
}
