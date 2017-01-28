package storage

import (
	"fmt"
	"math/rand"
	"strings"
	"time"

	shufflerpb "cobalt"

	"github.com/golang/protobuf/proto"
)

// LevelDBStore is an persistent store implementation of the Store interface.
type LevelDBStore struct {
	// Handle to LevelDB.
	db *leveldb
	// options
}

// NewLevelDB returns an implementation of store using LevelDB
// (https://github.com/google/leveldb).
func NewLevelDB(dbname string) (Store, error) {
	db, err := leveldb.OpenFile(dbname, nil)
	if err != nil {
		return nil, fmt.Errorf("Unable to open database: [%v]", err)
	}
	defer db.Close()

	return &LevelDBStore{
		db: db,
	}, nil
}

// Key returns the text representation of the given |ObservationMetadata|.
func key(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}

	// TODO(ukode) Change to a more efficient implementation that gives
	// shorter keys.
	// Append time in RFC3339 format to the end of the key for supporting faster
	// queries using ObservationMetadata as the prefix.
	t := time.Now()
	return strings.Join(proto.CompactTextString(om), "_", t.Format(time.RFC3339))
}

// AddObservation inserts |observationInfo| into MemStore under the key
// |metadata|.
// TODO(ukode): Replace ObservationInfo with EncMsg
func (store *MemStore) AddObservation(om *shufflerpb.ObservationMetadata, obInfo *ObservationInfo) error {
	if om == nil {
		return nil
	}

	err = db.Put([]byte(key(om)), []byte(obInfo), nil)

	return nil
}

// shuffle shuffles the list of ObservationInfos and returns a random ordering
// of Observations that are sent to the Analyzer.
func shuffle(obInfos []*ObservationInfo) []*ObservationInfo {
	numObservations := len(obInfos)

	// Get a random ordering for all messages. We assume that the random
	// number generator is appropriately seeded.
	perm := rand.Perm(numObservations)

	shuffledObservations := make([]*ObservationInfo, numObservations)
	for i, rnd := range perm {
		shuffledObservations[i] = obInfos[rnd]
	}

	return shuffledObservations
}

// GetObservations retrieves the list of ObservationInfos from MemStore
// for the given |metadata| key.
func (store *MemStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*ObservationInfo, error) {
	if om == nil {
		return nil, fmt.Errorf("Invalid metric [%v]", *om)
	}

	iter := db.NewIterator(util.BytesPrefix([]byte(keyPrefix(om))), nil)
	var obInfos []*ObservationInfos
	for iter.Next() {
		// Parse timestamp from key and place it inside ObInfo.
		obInfos = append(obInfos, iter.value())
	}
	iter.Release()
	err = iter.Error()
	if err == nil {
		return nil, fmt.Errorf("Metric %v doesn't exist in data store.", *om)
	}
	// TODO(ukode) to make this more efficient. There is no reason to shuffle
	// more than once. We should keep track of whether or not a shuffle is
	// required.
	return shuffle(obInfos), nil
}

// GetKeys returns the list of unique ObservationMetadata keys stored in
// MemStore.
func (store *MemStore) GetKeys() []*shufflerpb.ObservationMetadata {
	keys := []*shufflerpb.ObservationMetadata{}
	/*
		om := &shufflerpb.ObservationMetadata{}
		for k := range store.observationsMap {
			err := proto.UnmarshalText(k, om)
			if err != nil {
				break
			}
			keys = append(keys, om)
		}
	*/
	// TODO(ukode): Implement this using a separate metadata table
	return keys
}

// EraseAll deletes both the |metadata| key and all it's ObservationInfos from
// MemStore.
func (store *MemStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	err = db.Delete([]byte(key(om)), nil)
	return nil
}

// GetNumObservations returns the count of ObservationInfos for a given
// |metadata| key.
func (store *MemStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	if om == nil {
		return 0, fmt.Errorf("Invalid metric: [%v]", *om)
	}

	// TODO(ukode): Implement this using a separate table
	return 0, nil
}
