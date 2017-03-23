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
	"time"

	"cobalt"
	"shuffler"
)

// Store is a generic Shuffler data store interface to store and retrieve data
// from a local in-memory or persistent data store. Data store contains
// |ObservationMetadata| as keys and the corresponding list of |ObservationVal|
// as values.
type Store interface {
	// AddAllObservations adds all of the encrypted observations in all of the
	// ObservationBatches in |envelopeBatch| to the store. New |ObservationVal|s
	// are created to hold the values and the given |arrivalDayIndex|. Returns a
	// non-nil error if the arguments are invalid or the operation fails.
	AddAllObservations(envelopeBatch []*cobalt.ObservationBatch, arrivalDayIndex uint32) error

	// GetObservations returns a segment of the *shuffled* list of
	// ObservationVals for the given |metadata|.
	//
	// The returned segment will have size at most |maxResults|, which must be
	// positive. The |paginationToken| allows a caller to iteratively invoke
	// GetObservations() in order to obtain the full list of ObservationVals. On
	// the first invocation |paginationToken| should be empty. This indicates
	// that an initial segment of the list should be returned. If there are more
	// results than can be returned in a single invocation of GetObservations(),
	// |*paginationToken| will be updated to contain a token that may be used to
	// obtain the following segment. Otherwise |paginationToken| will be set to
	// the empty string. In the former case the caller may invoke
	// GetObservations() again using the updated value of |paginationToken| to
	// fetch the next segment.
	//
	// Returns an error if the arguments are invalid or if there is an error in
	// the underlying data store.
	GetObservations(metadata *cobalt.ObservationMetadata, maxResults uint64, paginationToken *string) ([]*shuffler.ObservationVal, error)

	// GetNumObservations returns the total count of ObservationVals in the data
	// store for the given |ObservationMmetadata| key or returns an error.
	GetNumObservations(metadata *cobalt.ObservationMetadata) (int, error)

	// GetKeys returns the list of all |ObservationMetadata| keys stored in the
	// data store or returns an error.
	GetKeys() ([]*cobalt.ObservationMetadata, error)

	// DeleteValues deletes the given |ObservationVal|s for |ObservationMetadata|
	// key from the data store or returns an error.
	DeleteValues(metadata *cobalt.ObservationMetadata, obVals []*shuffler.ObservationVal) error
}

// GetDayIndexUtc returns the day_index corresponding to the given Time |t|
// in the UTC time zone.
func GetDayIndexUtc(t time.Time) uint32 {
	epochTime := time.Date(1970, time.January, 1, 0, 0, 0, 0, time.UTC)
	return uint32(t.Sub(epochTime).Hours() / 24)
}

// NewObservationVal constructs an ObservationVal from the given
// |encryptedMessage|, |arrivalDayIndex| and |id| which should be a unique
// identifier for the new |ObservationVal|. Panics if |encryptedMessage|
// is nil.
func NewObservationVal(encryptedMessage *cobalt.EncryptedMessage, id string, arrivalDayIndex uint32) *shuffler.ObservationVal {
	if encryptedMessage == nil {
		panic("invalid encrypted message")
	}

	return &shuffler.ObservationVal{
		Id:                   id,
		ArrivalDayIndex:      arrivalDayIndex,
		EncryptedObservation: encryptedMessage,
	}
}
