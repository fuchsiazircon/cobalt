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
	"strconv"
	"sync"

	"github.com/golang/glog"
	"github.com/golang/protobuf/proto"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"

	"cobalt"
	"shuffler"
	rand_util "util"
)

var randGen rand_util.Random

// MemStore is an in-memory implementation of the Store interface.
type MemStore struct {
	// ObservationsMap is a map for storing observations. Map keys are serialized
	// |ObservationMetadata| strings that point to a list of |ObservationVal|s.
	observationsMap map[string][]*shuffler.ObservationVal

	// mu is the global mutex that protects all elements of the store
	mu sync.RWMutex
}

// NewMemStore creates an empty MemStore.
func NewMemStore() *MemStore {
	randGen = rand_util.NewDeterministicRandom(int64(1))

	return &MemStore{
		observationsMap: make(map[string][]*shuffler.ObservationVal),
	}
}

// Key returns the text representation of the given |ObservationMetadata|.
func key(om *cobalt.ObservationMetadata) string {
	if om == nil {
		return ""
	}

	return proto.CompactTextString(om)
}

// shuffle returns a random ordering of input ObservationVals.
func shuffle(obVals []*shuffler.ObservationVal) []*shuffler.ObservationVal {
	numObservations := len(obVals)

	// Get a random ordering for all messages. We assume that the random
	// number generator is appropriately seeded.
	perm := rand.Perm(numObservations)

	shuffledObservations := make([]*shuffler.ObservationVal, numObservations)
	for i, rnd := range perm {
		shuffledObservations[i] = obVals[rnd]
	}

	return shuffledObservations
}

// Parse the given |paginationToken| and return the starting rowKey for
// GetObservations() results derived from |*paginationToken|. If the input
// |*paginationToken| is empty, "0" is returned as the starting index.
//
// For invalid |*paginationToken|s, an error is returned along with starting
// index set to -1.
func parsePaginationToken(paginationToken *string, maxRange int) (int, error) {
	start := 0
	var err error
	if paginationToken != nil && *paginationToken != "" {
		if start, err = strconv.Atoi(*paginationToken); err != nil {
			return -1, grpc.Errorf(codes.InvalidArgument, "Pagination token [%s] must be an integer", *paginationToken)
		}

		if start < 0 || start >= maxRange {
			return -1, grpc.Errorf(codes.InvalidArgument, "Pagination token [%s] must be in the range [0:%d]", *paginationToken, maxRange)
		}
	}

	return start, nil
}

// AddAllObservations adds all of the encrypted observations in all of the
// ObservationBatches in |envelopeBatch| to the store. New |ObservationVal|s
// are created to hold the values and the given |arrivalDayIndex|. Returns a
// non-nil error if the arguments are invalid or the operation fails.
func (store *MemStore) AddAllObservations(envelopeBatch []*cobalt.ObservationBatch, dayIndex uint32) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	for _, batch := range envelopeBatch {
		if batch != nil {
			om := batch.GetMetaData()
			if om == nil {
				return grpc.Errorf(codes.InvalidArgument, "One of the ObservationBatches did not have meta_data set")
			}
			glog.V(3).Infoln(fmt.Sprintf("Received a batch of %d encrypted Observations.", len(batch.GetEncryptedObservation())))
			for _, encryptedObservation := range batch.GetEncryptedObservation() {
				if encryptedObservation == nil {
					return grpc.Errorf(codes.InvalidArgument, "The ObservationBatch with key %v contained a Null encrypted_observation", om)
				}

				id, err := randGen.RandomUint63(1<<63 - 1)
				if err != nil {
					return grpc.Errorf(codes.Internal, "Error in generating unique identifier for key [%v]: %v", om, err)
				}
				store.observationsMap[key(om)] = append(store.observationsMap[key(om)], NewObservationVal(encryptedObservation, strconv.Itoa(int(id)), dayIndex))
			}
		}
	}

	return nil
}

// GetObservations returns a segment of the *shuffled* list of
// ObservationVals for the given |metadata|.
//
// The returned segment will have size at most |maxResults|, which must be
// positive. The |paginationToken| allows a caller to iteratively invoke
// GetObservations() in order to obtain the full list of ObservationVals. On
// the first invocation |paginationToken| should be empty. This indicates
// that an initial segment of the list should be returned. If there are more
// results than can be returned in a single invocation of GetObservations(),
// |*paginationToken| will be updated to contain a token that may be used to
// obtain the following segment. Otherwise |paginationToken| will be set to
// the empty string. In the former case the caller may invoke
// GetObservations() again using the updated value of |paginationToken| to
// fetch the next segment.
//
// Returns an error if the arguments are invalid or if there is an error in
// the underlying data store.
func (store *MemStore) GetObservations(om *cobalt.ObservationMetadata, maxResults uint64, paginationToken *string) ([]*shuffler.ObservationVal, error) {
	if om == nil {
		panic("om is nil")
	}

	if maxResults <= 0 {
		return nil, grpc.Errorf(codes.InvalidArgument, "MaxResults must be positive.")
	}

	store.mu.RLock()
	defer store.mu.RUnlock()
	obVals, present := store.observationsMap[key(om)]
	if !present {
		return nil, grpc.Errorf(codes.InvalidArgument, "Key [%v] not found", om)
	}

	start, err := parsePaginationToken(paginationToken, len(obVals))
	if err != nil {
		setPaginationToken(paginationToken, "")
		return []*shuffler.ObservationVal{}, err
	}

	// paginationToken is valid
	end := start + int(maxResults)
	if (int(maxResults) < len(obVals)) && (end < len(obVals)) {
		obVals = obVals[start:end]
		setPaginationToken(paginationToken, strconv.Itoa(end))
	} else {
		obVals = obVals[start:]
		setPaginationToken(paginationToken, "")
	}

	// Shuffler data store layer guarantees that the list returned on Get() call
	// is always shuffled. In memstore, this is acheieved by shuffling the
	// |ObservationVal| result set.
	return shuffle(obVals), nil
}

// GetKeys returns the list of all |ObservationMetadata| keys stored in the
// data store or returns an error.
func (store *MemStore) GetKeys() ([]*cobalt.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*cobalt.ObservationMetadata{}
	for k := range store.observationsMap {
		om := &cobalt.ObservationMetadata{}
		err := proto.UnmarshalText(k, om)
		if err != nil {
			return nil, grpc.Errorf(codes.Internal, "Error in parsing keys: %v", err)
		}
		keys = append(keys, om)
	}
	return keys, nil
}

// DeleteValues deletes the given |ObservationVal|s for |ObservationMetadata|
// key from the data store or returns an error.
func (store *MemStore) DeleteValues(om *cobalt.ObservationMetadata, deleteObVals []*shuffler.ObservationVal) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	if om == nil {
		panic("om is nil")
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return grpc.Errorf(codes.InvalidArgument, "Key %v not found", om)
	}

	for _, deleteObVal := range deleteObVals {
		for i := 0; i < len(obVals); i++ {
			if deleteObVal.Id == obVals[i].Id {
				obVals[i] = obVals[len(obVals)-1]
				obVals[len(obVals)-1] = nil
				obVals = obVals[:len(obVals)-1]
			}
		}
	}
	store.observationsMap[key(om)] = obVals
	if len(obVals) == 0 {
		delete(store.observationsMap, key(om))
	}
	return nil
}

// GetNumObservations returns the total count of ObservationVals in the data
// store for the given |ObservationMmetadata| key or returns an error.
func (store *MemStore) GetNumObservations(om *cobalt.ObservationMetadata) (int, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	if om == nil {
		panic("om is nil")
	}

	obVals, present := store.observationsMap[key(om)]
	if !present {
		return 0, grpc.Errorf(codes.InvalidArgument, "Key %v not found", om)
	}

	return len(obVals), nil
}

// Reset clears the existing in-memory state for |store|.
func (store *MemStore) Reset() {
	store.mu.Lock()
	defer store.mu.Unlock()

	store.observationsMap = make(map[string][]*shuffler.ObservationVal)
}
