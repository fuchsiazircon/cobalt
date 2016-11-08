package storage

import (
	"context"
	"fmt"
	"reflect"
	"sync"

	shufflerpb "cobalt"
)

// The MemStore struct is a valid in-memory implementation of the Shuffler Data
// Layer indexed by unique metric key.
type MemStore struct {
	// ObservationsMap is a map indexed by ObersvationMetadata to a list of
	// sealed EncryptedMessages.
	observationsMap map[*shufflerpb.ObservationMetadata][]*shufflerpb.EncryptedMessage

	// mu is the global mutex that protects all elements of the store
	mu sync.RWMutex
}

// NewMemStore creates an empty MemStore.
func NewMemStore() *MemStore {
	return &MemStore{
		observationsMap: make(map[*shufflerpb.ObservationMetadata][]*shufflerpb.EncryptedMessage),
	}
}

// AddObservation inserts an encrypted message for a given ObservationMetadata.
func (store *MemStore) AddObservation(ctx context.Context, om *shufflerpb.ObservationMetadata, em *shufflerpb.EncryptedMessage) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	if om == nil {
		return nil
	}

	for key := range store.observationsMap {
		if reflect.DeepEqual(key, om) {
			store.observationsMap[key] = append(store.observationsMap[key], em)
			return nil
		}
	}

	store.observationsMap[om] = make([]*shufflerpb.EncryptedMessage, 0)
	store.observationsMap[om] = append(store.observationsMap[om], em)
	return nil
}

// GetObservations retrieves the list of EncryptedMessages from the store
// corresponding to a specific metric i.e., a unique ObservationMetadata.
func (store *MemStore) GetObservations(_ context.Context, om *shufflerpb.ObservationMetadata) ([]*shufflerpb.EncryptedMessage, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	for key, val := range store.observationsMap {
		if reflect.DeepEqual(key, om) {
			return val, nil
		}
	}

	return nil, fmt.Errorf("Metric %v doesn't exist in data store.", om)
}

// GetMetrics returns the list of unique metrics stored in shuffler datastore.
// These metrics are identified by unique ObservationMetadata keys.
func (store *MemStore) GetMetrics(_ context.Context) []*shufflerpb.ObservationMetadata {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	for k := range store.observationsMap {
		keys = append(keys, k)
	}
	return keys
}

// RemoveMetric deletes the list of EncryptedMessages for a given
// ObservationMetadata key.
func (store *MemStore) RemoveMetric(_ context.Context, om *shufflerpb.ObservationMetadata) error {
	store.mu.Lock()
	defer store.mu.Unlock()

	for key := range store.observationsMap {
		if reflect.DeepEqual(key, om) {
			delete(store.observationsMap, key)
			return nil
		}
	}
	return nil
}
