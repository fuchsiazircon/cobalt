package storage

import (
	"context"
	"fmt"
	"reflect"
	"strconv"
	"strings"
	"sync"

	"cobalt"
)

// The MemStore struct is a valid in-memory implementation of the Shuffler Data
// Layer indexed by unique metric key.
type MemStore struct {
	// ObservationsMap is a map indexed by ObersvationMetadata to a list of
	// sealed EncryptedMessages.
	observationsMap map[*cobalt.ObservationMetadata][]*cobalt.EncryptedMessage

	// mu is the global mutex that protects all elements of the store
	mu sync.RWMutex
}

// NewMemStore creates an empty MemStore.
func NewMemStore() *MemStore {
	return &MemStore{
		observationsMap: make(map[*cobalt.ObservationMetadata][]*cobalt.EncryptedMessage),
	}
}

// ToString returns ObservationMetadata contents in a human-readabale string
// format.
func ToString(om *cobalt.ObservationMetadata) string {
	if om == nil {
		return ""
	}

	s := []string{strconv.Itoa(int(om.CustomerId)),
		strconv.Itoa(int(om.ProjectId)),
		strconv.Itoa(int(om.MetricId)),
		strconv.Itoa(int(om.DayIndex))}
	return strings.Join(s, ":")
}

// AddObservation inserts an observation batch contents into the store.
func (store *MemStore) AddObservation(ctx context.Context, om *cobalt.ObservationMetadata, em *cobalt.EncryptedMessage) error {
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

	store.observationsMap[om] = make([]*cobalt.EncryptedMessage, 0)
	store.observationsMap[om] = append(store.observationsMap[om], em)
	return nil
}

// GetObservations retrieves the list of observations from the store
// corresponding to a specific metric i.e., a unique ObservationMetadata.
func (store *MemStore) GetObservations(_ context.Context, om *cobalt.ObservationMetadata) ([]*cobalt.EncryptedMessage, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	for key, val := range store.observationsMap {
		if reflect.DeepEqual(key, om) {
			return val, nil
		}
	}

	return nil, fmt.Errorf("Metric %v doesn't exist in data store.", om)
}

// GetMetrics returns the list of unique metrics stored in shuffler database.
// These metrics are identified by unique ObservationMetadata entities.
func (store *MemStore) GetMetrics(_ context.Context) []*cobalt.ObservationMetadata {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*cobalt.ObservationMetadata{}
	for k := range store.observationsMap {
		keys = append(keys, k)
	}
	return keys
}

// RemoveMetric deletes the list of stored observations for a given metric.
func (store *MemStore) RemoveMetric(_ context.Context, om *cobalt.ObservationMetadata) error {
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
