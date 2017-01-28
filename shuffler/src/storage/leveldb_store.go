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

package storage

import (
	shufflerpb "cobalt"
	"fmt"
	"os"
	"runtime"
	"sync"

	"github.com/golang/protobuf/proto"
	"github.com/syndtr/goleveldb/leveldb"
	"github.com/syndtr/goleveldb/leveldb/util"
)

var maxRows = uint64(1000)

// LevelDBStore is an persistent store implementation of the Store interface.
type LevelDBStore struct {
	// Path to leveldb database folder
	dbDir string

	// Observation database consisting of ObservationVals as values for each
	// rowkey (|ObservationMetadata|_<random_identifier>).
	db *leveldb.DB

	// Buckets is an in-memory map that contains list of all active keys and
	// a count of ObservationVals stored for each key. Each key is a string
	// representation of |ObservationMetadata|.
	buckets map[string]uint64

	// mu is the global mutex that protects all elements of |buckets| in-memory
	// map.
	mu sync.RWMutex

	// Max# of rows supported per keyPrefix.
	maxSize uint64
}

// NewPersistentStore returns an implementation of store using LevelDB
// (https://github.com/google/leveldb).
func NewPersistentStore(dbDirPath string) (*LevelDBStore, error) {
	if dbDirPath == "" {
		return nil, fmt.Errorf("Pls specify a valid db filepath: %v", dbDirPath)
	}
	db, err := leveldb.OpenFile(dbDirPath, nil)
	if err != nil {
		if db != nil {
			defer db.Close()
		}
		return nil, err
	}

	store := &LevelDBStore{
		dbDir:   dbDirPath,
		db:      db,
		buckets: make(map[string]uint64),
		maxSize: maxRows,
	}
	if err := store.initialize(); err != nil {
		return nil, err
	}

	return store, nil
}

// initialize populates in-memory metadata_db map by parsing rows from existing
// leveldb store.
func (store *LevelDBStore) initialize() error {
	iter := store.db.NewIterator(nil, nil)
	for iter.Next() {
		store.buckets[ExtractBKey(string(iter.Key()))]++
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return err
	}

	return nil
}

// Close method closes the database files and unlocks any resources used by
// leveldb.
func (store *LevelDBStore) close() error {
	if store.db != nil {
		if err := store.db.Close(); err != nil {
			return err
		}
		store.db = nil
	}
	runtime.GC()
	return nil
}

// AddObservation inserts an |ObservationVal| for key |ObservationMetadata|
// into LevelDBStore or an error if any.
func (store *LevelDBStore) AddObservation(om *shufflerpb.ObservationMetadata, val *shufflerpb.ObservationVal) error {
	if om == nil {
		return fmt.Errorf("Invalid key")
	}

	if val == nil {
		return fmt.Errorf("Invalid value for key: %v", *om)
	}

	randKey, err := PKey(om)
	if err != nil {
		return err
	}
	valBytes := []byte(proto.CompactTextString(val))
	if err := store.db.Put([]byte(randKey), valBytes, nil); err != nil {
		return err
	}

	// increment the counter
	store.mu.Lock()
	defer store.mu.Unlock()
	store.buckets[BKey(om)]++

	return nil
}

// GetObservations retrieves the shuffled list of ObservationVals from
// LevelDBStore for a given |ObservationMetadata| key, assuming that the
// resultant list fits in memory or an error if any. TODO(ukode): The api
// should be modified to return ObservationVals in batches for a given range,
// when the ObservationVal count is too large.
func (store *LevelDBStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error) {
	if om == nil {
		return nil, fmt.Errorf("Invalid key")
	}

	iter := store.db.NewIterator(util.BytesPrefix([]byte(BKey(om))), nil)
	var obVals []*shufflerpb.ObservationVal
	obVal := &shufflerpb.ObservationVal{}
	for iter.Next() {
		if err := proto.UnmarshalText(string(iter.Value()), obVal); err != nil {
			return nil, err
		}
		obVals = append(obVals, obVal)
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return nil, err
	}

	return obVals, nil
}

// GetKeys returns the list of all |ObservationMetadata| keys stored in
// LevelDBStore and also returns an error if any.
func (store *LevelDBStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	for bKey := range store.buckets {
		om, err := UnmarshalBKey(bKey)
		if err != nil {
			return nil, err
		}
		keys = append(keys, om)
	}
	return keys, nil
}

// EraseAll deletes both the |ObservationMetadata| key and all it's related
// ObservationVals from LevelDBStore, and returns an error if any.
func (store *LevelDBStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	// cleanup all rows from db that have the same keyPrefix for |om|.
	keyPrefix := []byte(BKey(om))
	batch := new(leveldb.Batch)
	iter := store.db.NewIterator(util.BytesPrefix(keyPrefix), nil)
	for iter.Next() {
		batch.Delete(iter.Key())
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return err
	}
	if err := store.db.Write(batch, nil); err != nil {
		return err
	}

	// update buckets map for the deleted key
	store.mu.Lock()
	defer store.mu.Unlock()
	delete(store.buckets, string(keyPrefix))
	return nil
}

// GetNumObservations returns the total count of ObservationVals saved for a
// given |ObservationMmetadata| key or an error if any.
func (store *LevelDBStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	if om == nil {
		return 0, fmt.Errorf("Invalid key")
	}

	store.mu.RLock()
	defer store.mu.RUnlock()
	count, present := store.buckets[BKey(om)]
	if !present {
		return 0, fmt.Errorf("Key %v not found.", *om)
	}

	return int(count), nil
}

// Reset clears the in-memory database state, deletes persistent state if
// |destroyDB| is set to true and sets up a fresh instance if |newInstance|
// is set to true. This api should be used with caution and only needed for
// testing.
func (store *LevelDBStore) Reset(newInstance bool, destroyDB bool) error {
	/*
		// This method is more graceful but takes too long to destroy even for a
		// small database of 10 records, instead using hard reset methods.
		for bKey := range store.buckets {
			om, err := UnmarshalBKey(bKey)
			if err != nil {
				return err
			}
			if err := store.EraseAll(om); err != nil {
				return err
			}
		}
	*/
	// clear buckets map
	store.mu.Lock()
	defer store.mu.Unlock()
	store.buckets = nil
	store.buckets = make(map[string]uint64)

	// clear and reset db instance
	store.close()
	if destroyDB {
		os.RemoveAll(store.dbDir)
	}
	if newInstance {
		newDb, err := leveldb.OpenFile(store.dbDir, nil)
		if err != nil {
			defer newDb.Close()
			return err
		}
		store.db = newDb
	}
	return nil
}
