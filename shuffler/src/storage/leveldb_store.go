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
	"runtime"
	"strconv"
	"strings"

	randutil "util"

	"github.com/golang/protobuf/proto"
	"github.com/syndtr/goleveldb/leveldb"
	"github.com/syndtr/goleveldb/leveldb/util"
)

var maxRows = uint64(1000)

// LevelDBStore is an persistent store implementation of the Store interface.
type LevelDBStore struct {
	// Observation database consisting of ObservationInfos as values for each
	// rowkey (|ObservationMetadata|+<random_identifier>).
	db *leveldb.DB

	// Metadata db that contains list of all active keys and their total counts
	// for a quick threshold check.
	metadatadb *leveldb.DB

	// Max# of rows supported per keyPrefix.
	maxSize uint64
}

// NewPersistentStore returns an implementation of store using LevelDB
// (https://github.com/google/leveldb).
func NewPersistentStore(storeDBFilePath string, metadataDBFilePath string) (*LevelDBStore, error) {
	if storeDBFilePath == "" || metadataDBFilePath == "" {
		return nil, fmt.Errorf("Pls  specify a valid filepath for storeDB [%v] and metadataDB [%v]", storeDBFilePath, metadataDBFilePath)
	}
	storedb, err := openDB(storeDBFilePath)
	if err != nil {
		return nil, err
	}

	metadatadb, err := openDB(metadataDBFilePath)
	if err != nil {
		return nil, err
	}

	return &LevelDBStore{
		db:         storedb,
		metadatadb: metadatadb,
		maxSize:    maxRows,
	}, nil
}

// openDB is an internal api to create and initialize the leveldb handles.
func openDB(dbFilePath string) (*leveldb.DB, error) {
	db, err := leveldb.OpenFile(dbFilePath, nil)
	if err != nil {
		defer db.Close()
		return nil, err
	}

	return db, nil
}

// Close method closes the database files and unlocks any resources used by
// leveldb.
func (store *LevelDBStore) Close() error {
	if store.db != nil {
		if err := store.db.Close(); err != nil {
			return err
		}
		store.db = nil
	}
	if store.metadatadb != nil {
		if err := store.metadatadb.Close(); err != nil {
			return err
		}
		store.metadatadb = nil
	}
	runtime.GC()
	return nil
}

// pKey returns the persistent store's key for storing Observations.
// Key consists of |ObservationMetadata| in text_format appended with a
// random unsigned 64-bit integer.
func pKey(om *shufflerpb.ObservationMetadata) (string, error) {
	if om == nil {
		return "", fmt.Errorf("Missing input")
	}

	// Append a random identifier to the ObservatioNmetadata key for performing
	// shuffling. Leveldb uses this random value to sort the keys as it saves the
	// entries in the backend db file, thereby shuffling the new entries as they
	// come in.
	randGenerator := &randutil.SecureRandom{}
	randID, err := randGenerator.RandomUint63(maxRows)
	if err != nil {
		return "", err
	}

	return strings.Join([]string{pKeyPrefix(om), strconv.Itoa(int(randID))}, "_"), nil
}

// pKeyPrefix returns the text representation of the given
// |ObservationMetadata| protobuf.
func pKeyPrefix(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}
	return proto.CompactTextString(om)
}

// AddObservation inserts |observationInfo| into LevelDBStore for a unique key
// derived from pkey(|ObservationMetadata|).
func (store *LevelDBStore) AddObservation(om *shufflerpb.ObservationMetadata, value *shufflerpb.ObservationVal) error {
	if om == nil {
		return fmt.Errorf("Invalid key: %v", *om)
	}

	if value == nil {
		return fmt.Errorf("Invalid value: %v", *value)
	}

	randKey, err := pKey(om)
	if err != nil {
		return err
	}
	val := []byte(proto.CompactTextString(value))
	if err := store.db.Put([]byte(randKey), val, nil); err != nil {
		return err
	}

	// increment the counter in |metadatadb|
	var count int
	if count, err = store.GetNumObservations(om); err != nil {
		//delete the entry from |db|
		if dErr := store.db.Delete([]byte(randKey), nil); dErr != nil {
			return fmt.Errorf("Too many DB errors, retry: %v, %v", err, dErr)
		}
		return err
	}
	if err := store.metadatadb.Put([]byte(pKeyPrefix(om)), []byte(strconv.Itoa(count+1)), nil); err != nil {
		//delete the entry from |db|
		if dErr := store.db.Delete([]byte(randKey), nil); dErr != nil {
			return fmt.Errorf("Too many DB errors, retry: %v, %v", err, dErr)
		}
		return err
	}

	return nil
}

// GetObservations retrieves the list of ObservationVals from LevelDBStore
// for the given |metadata| key.
func (store *LevelDBStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error) {
	if om == nil {
		return nil, fmt.Errorf("Invalid key [%v]", *om)
	}

	iter := store.db.NewIterator(util.BytesPrefix([]byte(pKeyPrefix(om))), nil)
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

// GetKeys returns the list of unique ObservationMetadata keys stored in
// LevelDBStore.
func (store *LevelDBStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	var keys []*shufflerpb.ObservationMetadata
	key := &shufflerpb.ObservationMetadata{}
	iter := store.metadatadb.NewIterator(nil, nil)
	for iter.Next() {
		if err := proto.UnmarshalText(string(iter.Key()), key); err != nil {
			return nil, err
		}
		keys = append(keys, key)
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return nil, err
	}

	return keys, nil
}

// EraseAll deletes both the |metadata| key and all it's ObservationInfos from
// LevelDBStore.
func (store *LevelDBStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	// cleanup metadata table
	keyPrefix := []byte(pKeyPrefix(om))
	if err := store.metadatadb.Delete(keyPrefix, nil); err != nil {
		return err
	}

	// cleanup actual contents
	batch := new(leveldb.Batch)
	iter := store.db.NewIterator(util.BytesPrefix(keyPrefix), nil)
	for iter.Next() {
		batch.Delete(iter.Key())
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return err
	}
	return store.db.Write(batch, nil)
}

// GetNumObservations returns the total_count of observations for a given key.
func (store *LevelDBStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	if om == nil {
		return 0, fmt.Errorf("Invalid key: [%v]", *om)
	}

	if present, err := store.metadatadb.Has([]byte(pKeyPrefix(om)), nil); !present {
		return 0, err
	}

	data, err := store.metadatadb.Get([]byte(pKeyPrefix(om)), nil)
	if err != nil {
		return 0, err
	}
	return strconv.Atoi(string(data))
}
