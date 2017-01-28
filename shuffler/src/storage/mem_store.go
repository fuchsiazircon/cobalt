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

	// TODO(ukode) Change to a more efficient implementation that gives
	// shorter keys.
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

// AddObservation inserts an |ObservationVal| for key |ObservationMetadata|
// into MemStore or an error if any.
func (store *MemStore) AddObservation(om *shufflerpb.ObservationMetadata, value *shufflerpb.ObservationVal) error {
	store.mu.Lock()
	defer store.mu.Unlock()
	if om == nil {
		return fmt.Errorf("Invalid key")
	}

	if value == nil {
		return fmt.Errorf("Invalid value for key: %v", *om)
	}

	store.observationsMap[key(om)] = append(store.observationsMap[key(om)], value)
	return nil
}

// GetObservations retrieves the shuffled list of ObservationVals from MemStore
// for a given |ObservationMetadata| key, assuming that the resultant list fits
// in memory or an error if any. TODO(ukode): The api should be modified to
// return ObservationVals in batches for a given range, when the ObservationVal
// count is too large.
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

// GetKeys returns the list of all |ObservationMetadata| keys stored in MemStore
// and also returns an error if any.
func (store *MemStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	om := &shufflerpb.ObservationMetadata{}
	var err error
	for k := range store.observationsMap {
		uErr := proto.UnmarshalText(k, om)
		if uErr != nil {
			err = fmt.Errorf("Error in parsing keys: %v, %v", err, uErr)
			break
		}
		keys = append(keys, om)
	}
	return keys, err
}

// EraseAll deletes both the |ObservationMetadata| key and all it's related
// ObservationVals from MemStore, and returns an error if any.
func (store *MemStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	delete(store.observationsMap, key(om))
	return nil
}

// GetNumObservations returns the total count of ObservationVals saved for a
// given |ObservationMmetadata| key or an error.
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
