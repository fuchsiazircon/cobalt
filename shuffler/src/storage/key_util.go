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
	"bytes"
	"encoding/base64"
	"encoding/binary"
	"fmt"
	"math"
	"strings"

	"github.com/golang/protobuf/proto"

	shufflerpb "cobalt"
	randutil "util"
)

// PKey returns the persistent store's key generated from |om| or an error.
// PKey consists of two parts: <BKey>_<Random_id>, where:
//   - BKey is the base64 encoding of the serialization of a |om|, which is also
//     used as an index into Persistent store's bucketSizes map.
//   - Random_id is the base64 encoding of a random 64-bit unsigned integer
//     generated using |SecureRandom|. This random id is also used for
//     shuffling the entries written to leveldb persistent store by the
//     underlying leveldb sort process.
// Panics if input |ObservationMetadata| is nil.
func PKey(om *shufflerpb.ObservationMetadata) ([]byte, string, error) {
	if om == nil {
		panic("Metadata is nil")
	}

	bKey, err := BKey(om)
	if err != nil {
		return []byte(""), "", err
	}

	return PKeyFromBKey(bKey)
}

// PKeyFromBKey takes the base64 encoding of a serialized ObservationMetada and
// returns the persistent store's key for storing Observations or an error.
// PKey consists of two parts: <BKey>_<Random_id>, where:
//   - BKey is the base64 encoding of the serialization of a |om|, which is also
//     used as an index into Persistent store's bucketSizes map.
//   - Random_id is the base64 encoding of a random 64-bit unsigned integer
//     generated using |SecureRandom|. This random id is also used for
//     shuffling the entries written to leveldb persistent store by the
//     underlying leveldb sort process.
// Panics if input |ObservationMetadata| is nil.
func PKeyFromBKey(bKey string) ([]byte, string, error) {
	if bKey == "" {
		panic("bKey is empty")
	}

	// Append a random identifier to the ObservatioNmetadata key for performing
	// shuffling. Leveldb uses this random value to sort the keys as it saves the
	// entries in the backend db file, thereby shuffling the new entries as they
	// come in.
	randGenerator := &randutil.SecureRandom{}
	randID, err := randGenerator.RandomUint63(math.MaxInt64)
	if err != nil {
		return []byte(""), "", err
	}

	buf := new(bytes.Buffer)
	if err = binary.Write(buf, binary.LittleEndian, randID); err != nil {
		return []byte(""), "", err
	}
	randStr := base64.StdEncoding.EncodeToString(buf.Bytes())

	return []byte(makeupRowKey(bKey, randStr)), randStr, nil
}

// BKey returns the key used for bucketSizes map in the leveldb persistent
// store. BKey is a base64 encoded string derived from marshalled
// |ObservationMetadata|. Panics if input |ObservationMetadata| is nil.
func BKey(om *shufflerpb.ObservationMetadata) (string, error) {
	if om == nil {
		panic("Metadata is nil")
	}
	omBytes, err := proto.Marshal(om)
	if err != nil {
		return "", err
	}
	return base64.StdEncoding.EncodeToString(omBytes), nil
}

// UnmarshalBKey decodes the value of Bkey to an |ObservationMetadata| or an
// error. Panics if input |bKey| is empty.
func UnmarshalBKey(bKey string) (*shufflerpb.ObservationMetadata, error) {
	if bKey == "" {
		panic("bKey is empty")
	}

	decodedBKey, err := base64.StdEncoding.DecodeString(bKey)
	if err != nil {
		return nil, err
	}
	om := &shufflerpb.ObservationMetadata{}
	if err := proto.Unmarshal(decodedBKey, om); err != nil {
		return nil, err
	}
	return om, nil
}

// ExtractBKey returns the base64 encoded key prefix i.e., bKey by removing the
// random identifier from the key. Panics if input |pKey| is empty and returns
// an error if pKey is corrupted.
func ExtractBKey(pKey string) (string, error) {
	if pKey == "" {
		panic("pKey is empty")
	}

	index := strings.LastIndex(pKey, "_")
	if index == -1 {
		return "", fmt.Errorf("pKey is invalid: %v", pKey)
	}
	return pKey[0:index], nil
}

// RowKey returns an existing |PKey| generated from |om| and the specified row
// key id. Row key id is the random identifier from the original PKey stored as
// a unique identifier inside |ObservationVal|.
func RowKey(om *shufflerpb.ObservationMetadata, id string) (string, error) {
	if om == nil {
		panic("Metadata is nil")
	}
	if id == "" {
		panic("Id is empty")
	}

	bKey, err := RowKeyPrefix(om)
	if err != nil {
		return "", err
	}
	return makeupRowKey(bKey, id), nil
}

// RowKeyPrefix returns the key prefix for the given ObservationMetadata
// |om| which is used in generating unique row keys and also as an index into
// |bucketSizes| map for LevelDBStore.
func RowKeyPrefix(om *shufflerpb.ObservationMetadata) (string, error) {
	if om == nil {
		panic("Metadata is nil")
	}

	bKey, err := BKey(om)
	if err != nil {
		return "", err
	}

	return bKey, nil
}

// makeupRowKey generates a new row key by joining |bKey| and a unique random
// identifier |idStr| using the "_" delimiter.
func makeupRowKey(bKey string, idStr string) string {
	if bKey == "" {
		panic("bKey is empty")
	}
	if idStr == "" {
		panic("Id is empty")
	}
	return strings.Join([]string{bKey, idStr}, "_")
}
