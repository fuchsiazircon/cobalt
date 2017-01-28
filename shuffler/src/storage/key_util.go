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
	"fmt"
	"strconv"
	"strings"

	"github.com/golang/protobuf/proto"

	shufflerpb "cobalt"
	randutil "util"
)

// Max# of rows supported per each keyPrefix.
const maxRows = uint64(1000)

// PKey returns the persistent store's key for storing Observations.
// PKey consists of two parts: <BKey>_<Random_id>, where:
//   - BKey is an encoded text version of |ObservationMetadata|, which is also
//     used as an index into Persistent store's buckets map.
//   - Random_id is a 64-bit unsigned integer generated using |SecureRandom|.
//     This random id is also used for shuffling the entries written to
//     leveldb persistent store by the underlying leveldb sort process.
func PKey(om *shufflerpb.ObservationMetadata) (string, error) {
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

	return strings.Join([]string{BKey(om), strconv.Itoa(int(randID))}, "_"), nil
}

// BKey returns the key used for buckets map in the leveldb persistent store.
// This key is just a text representation of the given |ObservationMetadata|.
func BKey(om *shufflerpb.ObservationMetadata) string {
	if om == nil {
		return ""
	}
	return proto.CompactTextString(om)
}

// UnmarshalBKey decodes the value of Bkey to an |ObservationMetadata|.
func UnmarshalBKey(bKey string) (*shufflerpb.ObservationMetadata, error) {
	if bKey == "" {
		return nil, fmt.Errorf("Invalid bKey: %v", bKey)
	}

	om := &shufflerpb.ObservationMetadata{}
	if err := proto.UnmarshalText(bKey, om); err != nil {
		return nil, err
	}
	return om, nil
}

// ExtractBKey returns the key prefix i.e., bKey by removing the random
// identifier from the key.
func ExtractBKey(pKey string) string {
	if pKey == "" {
		return ""
	}

	index := strings.LastIndex(pKey, "_")
	return pKey[0:index]
}
