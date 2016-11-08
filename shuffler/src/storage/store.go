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
	"cobalt"
	"context"
)

// Store interface provides functionality to store and retrieve data from a
// local in-memory or persistent data store.
type Store interface {
	// AddObservation inserts an observation batch contents into the store.
	AddObservation(context.Context, *cobalt.ObservationMetadata, *cobalt.EncryptedMessage) error

	// GetObservations retrieves the list of observations from the store
	// corresponding to a specific metric i.e., a unique ObservationMetadata.
	GetObservations(context.Context, *cobalt.ObservationMetadata) ([]*cobalt.EncryptedMessage, error)

	// GetMetrics returns the list of unique metrics stored in shuffler database.
	// These metrics are identified by unique ObservationMetadata entities.
	GetMetrics(context.Context) []*cobalt.ObservationMetadata

	// RemoveMetric deletes the list of stored observations for a given metric.
	RemoveMetric(context.Context, *cobalt.ObservationMetadata) error
}
