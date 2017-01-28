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

package storage

import (
	"fmt"
	"math/rand"
	"reflect"
	"sync"

	shufflerpb "cobalt"

	"github.com/golang/protobuf/proto"
)

// MemStore is an in-memory implementation of the Store interface.
type MemStore struct {
	// ObservationsMap is a map indexed by ObersvationMetadata to a list of
	// ObservationVal that contains sealed EncryptedMessages along with
	// |arrival_day_index|
	observationsMap map[string][]*shufflerpb.ObservationVal

	// mu is the global mutex that protects all elements of the store
	mu sync.RWMutex
}

// NewMemStore creates an empty MemStore.
func NewMemStore() *MemStore {
	return &MemStore{
		observationsMap: make(map[string][]*shufflerpb.ObservationVal),
	}
}

// Key returns the text representation of the given |ObservationMetadata|.
func key(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}

	return proto.CompactTextString(om)
}

// shuffle returns a random ordering of input ObservationVals.
func shuffle(obVals []*shufflerpb.ObservationVal) []*shufflerpb.ObservationVal {
	numObservations := len(obVals)

	// Get a random ordering for all messages. We assume that the random
	// number generator is appropriately seeded.
	perm := rand.Perm(numObservations)

	shuffledObservations := make([]*shufflerpb.ObservationVal, numObservations)
	for i, rnd := range perm {
		shuffledObservations[i] = obVals[rnd]
	}

	return shuffledObservations
}

// AddAllObservations adds all of the encrypted observations in all of the
// ObservationBatches in |envelopeBatch| to the store. New |ObservationVal|s
// are created to hold the values and the given |arrivalDayIndex|. Returns a
// non-nil error if the arguments are invalid or the operation fails.
func (store *MemStore) AddAllObservations(envelopeBatch []*shufflerpb.ObservationBatch, dayIndex uint32) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	for _, batch := range envelopeBatch {
		if batch != nil {
			om := batch.GetMetaData()
			if om == nil {
				return fmt.Errorf("Invalid key")
			}
			for _, encryptedObservation := range batch.GetEncryptedObservation() {
				if encryptedObservation == nil {
					return fmt.Errorf("Invalid encrypted observation for key: %v", *om)
				}
				store.observationsMap[key(om)] = append(store.observationsMap[key(om)], NewObservationVal(encryptedObservation, "", dayIndex))
			}
		}
	}

	return nil
}

// GetObservations returns the shuffled list of ObservationVals from the
// data store for the given |ObservationMetadata| key or returns an error.
// TODO(ukode): If the returned resultset cannot fit in memory, the api
// needs to be tweaked to return ObservationVals in batches.
func (store *MemStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	if om == nil {
		return nil, fmt.Errorf("Invalid key")
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return nil, fmt.Errorf("Key %v doesn't exist in data store.", *om)
	}
	// Shuffler data store layer guarantees that the list returned on Get() call
	// is always shuffled. In memstore, this is acheieved by shuffling the
	// |ObservationVal| result set.
	return shuffle(obVals), nil
}

// GetKeys returns the list of all |ObservationMetadata| keys stored in the
// data store or returns an error.
func (store *MemStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	om := &shufflerpb.ObservationMetadata{}
	for k := range store.observationsMap {
		err := proto.UnmarshalText(k, om)
		if err != nil {
			return nil, err
		}
		keys = append(keys, om)
	}
	return keys, nil
}

// DeleteAll deletes both the |ObservationMetadata| key and all it's related
// ObservationVals from the data store or returns an error.
func (store *MemStore) DeleteAll(om *shufflerpb.ObservationMetadata) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	if om == nil {
		return fmt.Errorf("Invalid key")
	}

	delete(store.observationsMap, key(om))
	return nil
}

// DeleteValues deletes the given |ObservationVal|s for |ObservationMetadata|
// key from the data store or returns an error.
func (store *MemStore) DeleteValues(om *shufflerpb.ObservationMetadata, deleteObVals []*shufflerpb.ObservationVal) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	if om == nil {
		return fmt.Errorf("Invalid key")
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return fmt.Errorf("Key %v doesn't exist in data store.", *om)
	}

	for _, deleteObVal := range deleteObVals {
		for i := 0; i < len(obVals); i++ {
			if reflect.DeepEqual(deleteObVal, obVals[i]) {
				obVals[i] = obVals[len(obVals)-1]
				obVals[len(obVals)-1] = nil
				obVals = obVals[:len(obVals)-1]
			}
		}
	}

	store.observationsMap[key(om)] = obVals
	return nil
}

// GetNumObservations returns the total count of ObservationVals in the data
// store for the given |ObservationMmetadata| key or returns an error.
func (store *MemStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	if om == nil {
		return 0, fmt.Errorf("Invalid key")
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return 0, fmt.Errorf("Key %v doesn't exist in data store.", *om)
	}

	return len(obVals), nil
}

// ResetMemStore is used for testing purposes to clear the existing in-memory
// state for |store|.
func ResetMemStore(store *MemStore) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	store.observationsMap = nil
	store.observationsMap = make(map[string][]*shufflerpb.ObservationVal)
	return nil
}
