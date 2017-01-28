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
	// ObservationInfo that contains sealed EncryptedMessages along with creation
	// timestamp.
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

// shuffle shuffles the list of ObservationInfos and returns a random ordering
// of Observations that are sent to the Analyzer.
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

// AddObservation inserts |observationInfo| into MemStore under the key
// |metadata|.
func (store *MemStore) AddObservation(om *shufflerpb.ObservationMetadata, value *shufflerpb.ObservationVal) error {
	store.mu.Lock()
	defer store.mu.Unlock()
	if om == nil {
		return fmt.Errorf("Invalid key: %v", *om)
	}

	if value == nil {
		return fmt.Errorf("Invalid value: %v", *value)
	}

	store.observationsMap[key(om)] = append(store.observationsMap[key(om)], value)
	return nil
}

// GetObservations retrieves the list of ObservationInfos from MemStore
// for the given |metadata| key.
func (store *MemStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	if om == nil {
		return nil, fmt.Errorf("Invalid metric [%v]", *om)
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return nil, fmt.Errorf("Metric %v doesn't exist in data store.", *om)
	}
	// Shuffler data store layer guarantees that the list returned on Get() call
	// is always shuffled. In memstore, this is acheieved by shuffling the
	// |ObservationVal| result set.
	return shuffle(obVals), nil
}

// GetKeys returns the list of unique ObservationMetadata keys stored in
// MemStore.
func (store *MemStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	om := &shufflerpb.ObservationMetadata{}
	for k := range store.observationsMap {
		err := proto.UnmarshalText(k, om)
		if err != nil {
			break
		}
		keys = append(keys, om)
	}
	return keys, nil
}

// EraseAll deletes both the |metadata| key and all it's ObservationInfos from
// MemStore.
func (store *MemStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	delete(store.observationsMap, key(om))
	return nil
}

// GetNumObservations returns the count of ObservationInfos for a given
// |metadata| key.
func (store *MemStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	if om == nil {
		return 0, fmt.Errorf("Invalid metric: [%v]", *om)
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return 0, fmt.Errorf("Metric %v doesn't exist in data store.", *om)
	}

	return len(obVals), nil
}
