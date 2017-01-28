// Copyright 2016 The Fuchsia Authors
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
	"time"
)

// GetDayIndex returns the difference of current time since epoch in days.
func GetDayIndex() uint32 {
	epochTime := time.Date(1970, time.January, 1, 0, 0, 0, 0, time.UTC)

	// TODO(ukode): This is a rough guestimate. calculating day_index is a bit
	// more complex where leap years need to be taken into account as well. This
	// code will be changed once we have the date_util implemented correctly.
	return uint32(time.Now().Sub(epochTime).Hours() / 24)
}

// GetStoreValue returns an |ObservationVal| object that contains the sealed
// encrypted observation |EncryptedMessage| and the UNIX epoch timestamp
// calculated in days from "" to track the age of the encrypted observation
// stored inside the Shuffler database layer.
func GetStoreValue(encryptedMessage *shufflerpb.EncryptedMessage) *shufflerpb.ObservationVal {
	if encryptedMessage == nil {
		return nil
	}
	return &shufflerpb.ObservationVal{
		DayIndex:             GetDayIndex(),
		EncryptedObservation: encryptedMessage,
	}
}

// Store is a generic Shuffler data store interface to store and retrieve data
// from a local in-memory or persistent data store. Data store contains
// ObservationMetadata as keys and the corresponding list of ObservationInfos
// as values.
type Store interface {
	// AddObservation inserts |observationInfo| into the data store under the key
	// |metadata|.
	AddObservation(metadata *shufflerpb.ObservationMetadata, value *shufflerpb.ObservationVal) error

	// GetObservations retrieves the shuffled list of ObservationInfos from the
	// data store for the given |metadata| key.
	GetObservations(metadata *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error)

	// GetNumObservations returns the count of ObservationInfos for a given
	// |metadata| key.
	GetNumObservations(metadata *shufflerpb.ObservationMetadata) (int, error)

	// GetKeys returns the list of unique ObservationMetadata keys stored in the
	// data store.
	GetKeys() ([]*shufflerpb.ObservationMetadata, error)

	// EraseAll deletes both the |metadata| key and all it's ObservationInfos
	// from the data store.
	EraseAll(metadata *shufflerpb.ObservationMetadata) error
}
