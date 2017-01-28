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

	"github.com/golang/glog"
	"github.com/golang/protobuf/proto"
	"github.com/syndtr/goleveldb/leveldb"
	"github.com/syndtr/goleveldb/leveldb/opt"
	"github.com/syndtr/goleveldb/leveldb/util"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"
)

// LevelDBStore is an persistent store implementation of the Store interface.
type LevelDBStore struct {
	// Path to leveldb database folder
	dbDir string

	// Observation database consisting of ObservationVals as values for each
	// rowkey (|ObservationMetadata|_<random_identifier>).
	db *leveldb.DB

	// bucketSizes is a map from active buckets to their current sizes. A
	// "bucket" is a set of ObservationVals with a common ObservationMetadata.
	// The keys to this map are string representations of ObservationMetadata and
	// the values are the number of entries in |db| corresponding to that
	// ObservationMetadata. Note that a single bucket is represented by many rows
	// of |db|.
	bucketSizes map[string]uint64

	// mu is the global mutex that protects all elements of |bucketSizes| in-memory
	// map.
	mu sync.RWMutex
}

// NewLevelDBStore returns an implementation of store using LevelDB
// (https://github.com/google/leveldb).
func NewLevelDBStore(dbDirPath string) (*LevelDBStore, error) {
	db, err := leveldb.OpenFile(dbDirPath, nil)
	if err != nil {
		if db != nil {
			db.Close()
		}
		return nil, err
	}

	store := &LevelDBStore{
		dbDir:       dbDirPath,
		db:          db,
		bucketSizes: make(map[string]uint64),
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
		store.bucketSizes[ExtractBKey(string(iter.Key()))]++
	}
	iter.Release()
	if err := iter.Error(); err != nil {
		return err
	}

	return nil
}

// close closes the database files and unlocks any resources used by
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

// makeDBKey generates a random db key for each row from |ObservationMetadata|.
func makeDBKey(om *shufflerpb.ObservationMetadata) ([]byte, string, error) {
	if om == nil {
		return []byte(""), "", grpc.Errorf(codes.InvalidArgument, "One of the observation's MetaData field is not set.")
	}

	randKey, id, err := PKey(om)
	if err != nil || id == "" || randKey == "" {
		glog.V(2).Infoln("PKey() failed with error:", err, "for metadata [", om, "]")
		return []byte(""), "", grpc.Errorf(codes.Internal, "Error in processing observation for metadata [%v]", om)
	}
	return []byte(randKey), id, nil
}

// makeDBVal generates a new |ObservationVal| from an |encryptedObservation|,
// |arrivalDayIndex| and an unique |id|.
func makeDBVal(encryptedObservation *shufflerpb.EncryptedMessage, id string, arrivalDayIndex uint32) ([]byte, error) {
	if encryptedObservation == nil {
		return []byte(""), fmt.Errorf("EncryptedObservation was not set.")
	}

	valBytes, err := proto.Marshal(NewObservationVal(encryptedObservation, id, arrivalDayIndex))
	if err != nil {
		return []byte(""), err
	}
	return valBytes, nil
}

// AddAllObservations adds all of the encrypted observations in all of the
// ObservationBatches in |envelopeBatch| to the store. New |ObservationVal|s
// are created to hold the values and the given |arrivalDayIndex|. Returns a
// non-nil error if the arguments are invalid or the operation fails.
func (store *LevelDBStore) AddAllObservations(envelopeBatch []*shufflerpb.ObservationBatch, arrivalDayIndex uint32) error {
	dbBatch := new(leveldb.Batch)

	tmpBucketSizes := make(map[string]uint64)
	emptyBatches := 0

	// process all observations into a tmp |dbBatch|
	for _, batch := range envelopeBatch {
		if batch == nil {
			glog.Errorf("One of the Observationbatches is not set.")
			emptyBatches++
		}

		om := batch.GetMetaData()
		for _, encryptedObservation := range batch.GetEncryptedObservation() {
			// generate a new random key for each encrypted observation
			key, id, err := makeDBKey(om)
			if err != nil {
				return err
			}

			val, err := makeDBVal(encryptedObservation, id, arrivalDayIndex)

			if err != nil {
				return grpc.Errorf(codes.InvalidArgument, "One of the encrypted_observations in one of the ObservationBatches with metadata [%v] was null", om)
			}

			/*
				fmt.Printf("Test Key is:%v\n", string(key))

				testVal := &shufflerpb.ObservationVal{}
				proto.Unmarshal(val, testVal)
				fmt.Printf("Test Val is:%v\n", testVal)
			*/

			dbBatch.Put(key, val)
			tmpBucketSizes[ExtractBKey(string(key))]++
		}
	}

	if emptyBatches == len(envelopeBatch) {
		return grpc.Errorf(codes.InvalidArgument, "Envelope is empty.")
	}

	// commit |dbBatch|
	woptions := &opt.WriteOptions{
		NoWriteMerge: true,
		Sync:         true,
	}
	if err := store.db.Write(dbBatch, woptions); err != nil {
		glog.V(2).Infoln("AddAllObservations failed with error:", err)
		return grpc.Errorf(codes.Internal, "Internal error in processing the ObservationBatch.")
	}

	// update counts for all keys
	store.mu.Lock()
	defer store.mu.Unlock()
	for k := range tmpBucketSizes {
		store.bucketSizes[k] += tmpBucketSizes[k]
	}

	return nil
}

// GetObservations returns the shuffled list of ObservationVals from the
// data store for the given |ObservationMetadata| key or returns an error.
// TODO(ukode): If the returned resultset cannot fit in memory, the api
// needs to be tweaked to return ObservationVals in batches.
func (store *LevelDBStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error) {
	if om == nil {
		panic("observation metadata is nil")
	}

	bKey, err := BKey(om)
	if err != nil {
		return nil, err
	}
	iter := store.db.NewIterator(util.BytesPrefix([]byte(bKey)), nil)
	var obVals []*shufflerpb.ObservationVal
	obVal := &shufflerpb.ObservationVal{}
	for iter.Next() {
		if err := proto.Unmarshal(iter.Value(), obVal); err != nil {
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

// GetKeys returns the list of all |ObservationMetadata| keys stored in the
// data store or returns an error.
func (store *LevelDBStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	store.mu.RLock()
	defer store.mu.RUnlock()

	keys := []*shufflerpb.ObservationMetadata{}
	for bKey := range store.bucketSizes {
		om, err := UnmarshalBKey(bKey)
		if err != nil {
			return nil, err
		}
		keys = append(keys, om)
	}
	return keys, nil
}

// DeleteAll deletes both the |ObservationMetadata| key and all it's related
// ObservationVals from the data store or returns an error.
func (store *LevelDBStore) DeleteAll(om *shufflerpb.ObservationMetadata) error {
	if om == nil {
		panic("observation metadata is nil")
	}

	// cleanup all rows from db that have the same keyPrefix for |om|.
	bKey, err := BKey(om)
	if err != nil {
		return err
	}
	keyPrefix := []byte(bKey)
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

	// update bucketSizes map for the deleted key
	store.mu.Lock()
	defer store.mu.Unlock()
	delete(store.bucketSizes, string(keyPrefix))
	return nil
}

// DeleteValues deletes the given |ObservationVal|s for |ObservationMetadata|
// key from the data store or returns an error.
func (store *LevelDBStore) DeleteValues(om *shufflerpb.ObservationMetadata, obVals []*shufflerpb.ObservationVal) error {
	if om == nil {
		panic("observation metadata is nil")
	}

	if len(obVals) == 0 {
		return nil
	}

	batch := new(leveldb.Batch)
	for _, obVal := range obVals {
		rowKey, err := RowKey(om, obVal.Id)
		if err != nil {
			return err
		}
		batch.Delete([]byte(rowKey))
	}

	if err := store.db.Write(batch, nil); err != nil {
		return err
	}

	// update bucketSizes map for the deleted rows
	store.mu.Lock()
	defer store.mu.Unlock()
	bKey, err := BKey(om)
	if err != nil {
		return err
	}
	store.bucketSizes[bKey] -= uint64(len(obVals))
	return nil
}

// GetNumObservations returns the total count of ObservationVals in the data
// store for the given |ObservationMmetadata| key or returns an error.
func (store *LevelDBStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	if om == nil {
		return 0, fmt.Errorf("observation metadata is nil")
	}

	store.mu.RLock()
	defer store.mu.RUnlock()
	bKey, err := BKey(om)
	if err != nil {
		return 0, err
	}
	count, present := store.bucketSizes[bKey]
	if !present {
		return 0, fmt.Errorf("Key %v not found.", *om)
	}

	return int(count), nil
}

// ResetLevelDBStore is used for testing purposes to clear any in-memory caches
// and deletes all data from the |store| if |destroy| is true, and recreates a
// new empty store if |newInstance| is true.
func ResetLevelDBStore(store *LevelDBStore, newInstance bool, destroy bool) error {

	// clear bucketSizes map
	store.mu.Lock()
	defer store.mu.Unlock()
	store.bucketSizes = nil
	store.bucketSizes = make(map[string]uint64)

	// clear and reset db instance
	store.close()
	if destroy {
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
