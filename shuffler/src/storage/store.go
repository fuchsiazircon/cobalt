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

// Store is a generic Shuffler data store interface to store and retrieve data
// from a local in-memory or persistent data store. Data store contains
// |ObservationMetadata| as keys and the corresponding list of |ObservationVal|
// as values.
type Store interface {
	// AddObservation inserts an |ObservationVal| for key |ObservationMetadata|
	// into the data store or an error if any.
	AddObservation(metadata *shufflerpb.ObservationMetadata, value *shufflerpb.ObservationVal) error

	// GetObservations retrieves the shuffled list of ObservationVals from the
	// data store for a given |ObservationMetadata| key, assuming that the
	// resultant list fits in memory or an error if any. TODO(ukode): The api
	// should be modified to return ObservationVals in batches for a given range,
	// when the ObservationVal count is too large.
	GetObservations(metadata *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error)

	// GetNumObservations returns the total count of ObservationVals saved for a
	// given |ObservationMmetadata| key or an error.
	GetNumObservations(metadata *shufflerpb.ObservationMetadata) (int, error)

	// GetKeys returns the list of all |ObservationMetadata| keys stored in the
	// data store and also returns an error if any.
	GetKeys() ([]*shufflerpb.ObservationMetadata, error)

	// EraseAll deletes both the |ObservationMetadata| key and all it's related
	// ObservationVals from the data store, and returns an error if any.
	EraseAll(metadata *shufflerpb.ObservationMetadata) error
}

// GetDayIndexUtc returns the day_index based on the current time in the UTC
// timezone.
func GetDayIndexUtc() uint32 {
	epochTime := time.Date(1970, time.January, 1, 0, 0, 0, 0, time.UTC)
	return uint32(time.Now().Sub(epochTime).Hours() / 24)
}

// NewObservationVal constructs an ObservationVal that wraps the given
// |encryptedMessage| and includes the current DayIndex.
func NewObservationVal(encryptedMessage *shufflerpb.EncryptedMessage) *shufflerpb.ObservationVal {
	if encryptedMessage == nil {
		return nil
	}
	return &shufflerpb.ObservationVal{
		ArrivalDayIndex:      GetDayIndexUtc(),
		EncryptedObservation: encryptedMessage,
	}
}
