package storage

import (
	"context"
	"fmt"
	"reflect"
	"sync"

	shufflerpb "cobalt"
)

// The MemStore struct is a valid in-memory implementation of the Shuffler Data
// Layer indexed by unique ObservationMetadata key.
type MemStore struct {
	// ObservationsMap is a map indexed by ObersvationMetadata to a list of
	// ObservationInfo that contains sealed EncryptedMessages along with creation
	// timestamp.
	observationsMap map[shufflerpb.ObservationMetadata][]*ObservationInfo

	// mu is the global mutex that protects all elements of the store
	mu sync.RWMutex
}

// NewMemStore creates an empty MemStore.
func NewMemStore() *MemStore {
	return &MemStore{
		observationsMap: make(map[shufflerpb.ObservationMetadata][]*ObservationInfo),
	}
}

// AddObservation inserts an ObservationInfo containing a sealed encrypted
// message along with creation timestamp for any given ObservationMetadata.
func (store *MemStore) AddObservation(ctx context.Context, om shufflerpb.ObservationMetadata, obInfo *ObservationInfo) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	store.observationsMap[om] = append(store.observationsMap[om], obInfo)
	return nil
}

// GetObservations retrieves the list of ObservationInfos from the
// shuffler datastore corresponding to a given ObservationMetadata key.
func (store *MemStore) GetObservations(_ context.Context, om shufflerpb.ObservationMetadata) ([]*ObservationInfo, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	for key, val := range store.observationsMap {
		if reflect.DeepEqual(key, om) {
			return val, nil
		}
	}

	return nil, fmt.Errorf("Metric %v doesn't exist in data store.", om)
}

// GetKeys returns the list of unique ObservationMetadata keys stored in
// shuffler datastore.
func (store *MemStore) GetKeys(_ context.Context) []shufflerpb.ObservationMetadata {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []shufflerpb.ObservationMetadata{}
	for k := range store.observationsMap {
		keys = append(keys, k)
	}
	return keys
}

// EraseAll deletes both the ObservationMetadata key and all its
// corresponding ObservationInfos.
func (store *MemStore) EraseAll(_ context.Context, om shufflerpb.ObservationMetadata) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	delete(store.observationsMap, om)
	return nil
}
