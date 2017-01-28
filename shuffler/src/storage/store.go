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
	// AddAllObservations takes an |ObservationBatch| as input and writes each
	// individual |EncryptedObservation| as a separate row in the database or
	// returns an error. Each key is randomized before writing to the database so
	// that the order of the incoming batch is not preserved at rest.
	AddAllObservations(envelopeBatch []*shufflerpb.ObservationBatch, dayIndex uint32) error

	// GetObservations returns the shuffled list of ObservationVals from the
	// data store for the given |ObservationMetadata| key or returns an error.
	// TODO(ukode): If the returned resultset cannot fit in memory, the api
	// needs to be tweaked to return ObservationVals in batches.
	GetObservations(metadata *shufflerpb.ObservationMetadata) ([]*shufflerpb.ObservationVal, error)

	// GetNumObservations returns the total count of ObservationVals in the data
	// store for the given |ObservationMmetadata| key or returns an error.
	GetNumObservations(metadata *shufflerpb.ObservationMetadata) (int, error)

	// GetKeys returns the list of all |ObservationMetadata| keys stored in the
	// data store or returns an error.
	GetKeys() ([]*shufflerpb.ObservationMetadata, error)

	// EraseAll deletes both the |ObservationMetadata| key and all it's related
	// ObservationVals from the data store or returns an error.
	EraseAll(metadata *shufflerpb.ObservationMetadata) error

	// EraseRows deletes specified rows for |ObservationMetadata| key from the
	// data store or returns an error.
	EraseRows(metadata *shufflerpb.ObservationMetadata, obVals []*shufflerpb.ObservationVal) error

	// ResetDBForTesting clears the in-memory database state, deletes persistent
	// state if |destroyDB| is set to true and sets up a fresh instance if
	// |newInstance| is set to true. This api should be used with caution and
	// only needed for testing.
	ResetDBForTesting(newInstance bool, destroyDB bool) error
}

// GetDayIndexUtc returns the day_index based on the current time in the UTC
// timezone.
func GetDayIndexUtc(currentTime time.Time) uint32 {
	epochTime := time.Date(1970, time.January, 1, 0, 0, 0, 0, time.UTC)
	return uint32(currentTime.Sub(epochTime).Hours() / 24)
}

// NewObservationVal constructs an ObservationVal that wraps the given
// |encryptedMessage| and includes the current DayIndex and RowKeySuffix.
// RowKeySuffix is used for constructing the row key for persistent data
// store. Panics if |encryptedMessage| is nil.
func NewObservationVal(encryptedMessage *shufflerpb.EncryptedMessage, rowKeySuffix string, dayIndex uint32) *shufflerpb.ObservationVal {
	if encryptedMessage == nil {
		panic("invalid encrypted message")
	}

	if dayIndex == 0 {
		dayIndex = GetDayIndexUtc(time.Now())
	}
	return &shufflerpb.ObservationVal{
		ArrivalDayIndex:      dayIndex,
		EncryptedObservation: encryptedMessage,
		RowKeySuffix:         rowKeySuffix,
	}
}
