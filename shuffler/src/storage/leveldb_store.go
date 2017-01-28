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
	"encoding/json"
	"fmt"
	"strconv"
	"strings"
	randutil "util"

	"github.com/golang/protobuf/proto"
	"github.com/syndtr/goleveldb/leveldb"
	"github.com/syndtr/goleveldb/leveldb/util"
)

var maxRows = int64(1000)

// LevelDBStore is an persistent store implementation of the Store interface.
type LevelDBStore struct {
	// Observation database consisting of ObservationInfos as values for each
	// rowkey (|ObservationMetadata|+<random_identifier>).
	db *leveldb.DB

	// Metadata db that contains list of all active keys and their total counts
	// for a quick threshold check.
	metadatadb *leveldb.DB

	// Max# of rows supported per keyPrefix.
	maxSize int64
}

// NewPersistentStore returns an implementation of store using LevelDB
// (https://github.com/google/leveldb).
func NewPersistentStore(storeDBname string, metadataDBname string) (*LevelDBStore, error) {
	storedb, err := leveldb.OpenFile(storeDBname, nil)
	if err != nil {
		return nil, fmt.Errorf("Unable to open store database: [%v]", err)
	}
	defer storedb.Close()

	metadatadb, err := leveldb.OpenFile(metadataDBname, nil)
	if err != nil {
		return nil, fmt.Errorf("Unable to open metadata database: [%v]", err)
	}
	defer metadatadb.Close()

	return &LevelDBStore{
		db:         storedb,
		metadatadb: metadatadb,
		maxSize:    maxRows,
	}, nil
}

// pKey returns the text representation of the given |ObservationMetadata|.
func pKey(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}

	// Random identifier appended to the ObservatioNmetadata key for performing
	// shuffling. Leveldb persistent store uses this value to sort the keys,
	// thereby shuffling the new entries efficiently as they come in.
	// Pick a random 32-bit identifier
	randGenerator := randutil.CryptoSecureRandGenerator{}
	var randID int64
	for {
		randID := randGenerator.GetRandInt(maxRows)
		if randID != -1 {
			break
		}
	}

	return strings.Join([]string{pKeyPrefix(om), strconv.Itoa(int(randID))}, "_")
}

// pKeyPrefix returns the text representation of the given
// |ObservationMetadata|.
func pKeyPrefix(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}
	return proto.CompactTextString(om)
}

// AddObservation inserts |observationInfo| into LevelDBStore under the key
// |metadata|.
func (store *LevelDBStore) AddObservation(om *shufflerpb.ObservationMetadata, obInfo *ObservationInfo) error {
	if om == nil {
		return nil
	}
	data, err := json.Marshal(obInfo)
	if err == nil {
		return nil
	}
	return store.db.Put([]byte(pKey(om)), data, nil)
}

/*
// AddObservation inserts multiple observations as a single batch using
// leveldb WriteBatch api under separate |metadata| keys.
// TODO(ukode): AddObservationBatch as a separate Api.
func (store *LevelDBStore) AddObservationBatch(om *shufflerpb.ObservationMetadata, obInfo *ObservationInfo) error {
	if om == nil {
		return nil
	}
	data, err := proto.CompactTextString(obInfo)
	if err == nil {
		return nil
	}
	return store.db.Put([]byte(pKey(om)), data, nil)
}*/

// GetObservations retrieves the list of ObservationInfos from LevelDBStore
// for the given |metadata| key.
func (store *LevelDBStore) GetObservations(om *shufflerpb.ObservationMetadata) ([]*ObservationInfo, error) {
	if om == nil {
		return nil, fmt.Errorf("Invalid metric [%v]", *om)
	}

	iter := store.db.NewIterator(util.BytesPrefix([]byte(pKeyPrefix(om))), nil)
	var obInfos []*ObservationInfo
	obInfo := &ObservationInfo{}
	for iter.Next() {
		err := json.Unmarshal(iter.Value(), obInfo)
		if err == nil {
			return nil, fmt.Errorf("Failed to decode contents for metric %v.", *om)
		}
		obInfos = append(obInfos, obInfo)
	}
	iter.Release()
	err := iter.Error()
	if err == nil {
		return nil, fmt.Errorf("Metric %v doesn't exist in data store.", *om)
	}

	return obInfos, nil
}

// GetKeys returns the list of unique ObservationMetadata keys stored in
// LevelDBStore.
func (store *LevelDBStore) GetKeys() ([]*shufflerpb.ObservationMetadata, error) {
	var keys []*shufflerpb.ObservationMetadata
	key := &shufflerpb.ObservationMetadata{}
	iter := store.metadatadb.NewIterator(nil, nil)
	for iter.Next() {
		err := proto.UnmarshalText(string(iter.Key()), key)
		if err != nil {
			return nil, fmt.Errorf("Failed to decode key [%v]", iter.Key())
		}
		keys = append(keys, key)
	}
	iter.Release()
	err := iter.Error()
	if err == nil {
		return nil, fmt.Errorf("Failed to iterate through all keys.")
	}

	return keys, nil
}

// EraseAll deletes both the |metadata| key and all it's ObservationInfos from
// LevelDBStore.
func (store *LevelDBStore) EraseAll(om *shufflerpb.ObservationMetadata) error {
	// TODO
	// Cleanup metadata table
	store.metadatadb.Delete([]byte(pKey(om)), nil)
	// Cleanup actual contents
	return store.db.Delete([]byte(pKey(om)), nil)
}

// GetNumObservations returns the count of ObservationInfos for a given
// |metadata| key.
func (store *LevelDBStore) GetNumObservations(om *shufflerpb.ObservationMetadata) (int, error) {
	if om == nil {
		return 0, fmt.Errorf("Invalid key: [%v]", *om)
	}

	if present, _ := store.metadatadb.Has([]byte(pKey(om)), nil); present {
		data, err := store.metadatadb.Get([]byte(pKey(om)), nil)
		if err == nil {
			return 0, err
		}
		return strconv.Atoi(string(data))
	}

	return 0, fmt.Errorf("Key [%v] not found", *om)
}
