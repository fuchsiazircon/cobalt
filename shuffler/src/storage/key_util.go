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
	"math"
	"strings"

	"github.com/golang/protobuf/proto"

	shufflerpb "cobalt"
	randutil "util"
)

// PKey returns the persistent store's key for storing Observations or an error.
// PKey consists of two parts: <BKey>_<Random_id>, where:
//   - BKey is the base64 encoding of the serialization of a |om|, which is also
//     used as an index into Persistent store's bucketSizes map.
//   - Random_id is the base64 encoding of a random 64-bit unsigned integer
//     generated using |SecureRandom|. This random id is also used for
//     shuffling the entries written to leveldb persistent store by the
//     underlying leveldb sort process.
// Panics if input |ObservationMetadata| is nil.
func PKey(om *shufflerpb.ObservationMetadata) (string, string, error) {
	if om == nil {
		panic("Metadata is nil")
	}

	// Append a random identifier to the ObservatioNmetadata key for performing
	// shuffling. Leveldb uses this random value to sort the keys as it saves the
	// entries in the backend db file, thereby shuffling the new entries as they
	// come in.
	randGenerator := &randutil.SecureRandom{}
	randID, err := randGenerator.RandomUint63(math.MaxInt64)
	if err != nil {
		return "", "", err
	}

	buf := new(bytes.Buffer)
	if err = binary.Write(buf, binary.LittleEndian, randID); err != nil {
		return "", "", err
	}
	randStr := base64.StdEncoding.EncodeToString(buf.Bytes())

	bKey, err := BKey(om)
	if err != nil {
		return "", "", err
	}
	return makeupRowKey(bKey, randStr), randStr, nil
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
// random identifier from the key. Panics if input |pKey| is invalid.
func ExtractBKey(pKey string) string {
	if pKey == "" {
		panic("pKey is empty")
	}

	index := strings.LastIndex(pKey, "_")
	if index == -1 {
		panic("pKey is invalid")
	}
	return pKey[0:index]
}

// RowKey returns an existing |PKey| generated from |ObservationMetadata| and
// the specified row key id. Row key id is the random identifier from the
// original PKey stored as a unique identifier inside |ObservationVal|.
func RowKey(om *shufflerpb.ObservationMetadata, id string) (string, error) {
	if om == nil {
		panic("Metadata is nil")
	}
	if id == "" {
		panic("Id is empty")
	}
	bKey, err := BKey(om)
	if err != nil {
		return "", err
	}
	return makeupRowKey(bKey, id), nil
}

func makeupRowKey(bKey string, idStr string) string {
	if bKey == "" {
		panic("bKey is empty")
	}
	if idStr == "" {
		panic("Id is empty")
	}
	return strings.Join([]string{bKey, idStr}, "_")
}
