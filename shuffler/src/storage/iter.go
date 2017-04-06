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
	"shuffler"
)

// Iterator is used to iterate over a DB snapshot in successive calls.
type Iterator interface {
	// Next moves the iterator to the next entry and returns true. It returns
	// false if the iterator is exhausted.
	Next() bool

	// Size returns the total count of entries saved in the Iterator irrespective
	// of the current pointer.
	Size() uint64

	// Get returns the current entry the Iterator is pointing to or an error if
	// the current entry cannot be fetched.
	Get() (*shuffler.ObservationVal, error)

	// GetAll returns all the saved entries and resets Iterator state
	// irrespective of the current pointer.
	GetAll() []*shuffler.ObservationVal

	// Close resets the Iterator state
	Close()
}

// MemStoreIterator provides an iterator for parsing MemStore ObservationVals.
type MemStoreIterator struct {
	obVals  []*shuffler.ObservationVal
	current int
}

// NewMemStoreIterator builds and initializes a new iterator with the given
// state.
func NewMemStoreIterator(obVals []*shuffler.ObservationVal) Iterator {
	if len(obVals) == 0 {
		panic("ObservationVal list is empty")
	}

	return &MemStoreIterator{
		obVals:  obVals,
		current: -1,
	}
}

// Get returns the current entry the Iterator is pointing to or an error if
// the current entry cannot be fetched.
func (mi *MemStoreIterator) Get() (*shuffler.ObservationVal, error) {
	if mi == nil {
		panic("MemStoreIterator is nil")
	}

	if mi.current >= len(mi.obVals) {
		mi.Close()
		return nil, fmt.Errorf("Iterator's current state is corrupted.")
	}

	return mi.obVals[mi.current], nil
}

// GetAll returns all the saved entries and resets Iterator state
// irrespective of the current pointer.
func (mi *MemStoreIterator) GetAll() []*shuffler.ObservationVal {
	if mi == nil {
		panic("MemStoreIterator is nil")
	}

	obVals := mi.obVals
	mi.Close()
	return obVals
}

// Size returns the total count of entries saved in the Iterator irrespective
// of the current pointer.
func (mi *MemStoreIterator) Size() uint64 {
	if mi == nil {
		panic("MemStoreIterator is nil")
	}

	return uint64(len(mi.obVals))
}

// Next moves the iterator to the next entry and returns true. It returns
// false if the iterator is exhausted.
func (mi *MemStoreIterator) Next() bool {
	if mi == nil {
		panic("MemStoreIterator is nil")
	}

	if len(mi.obVals) == 0 {
		return false
	}

	mi.current++
	if mi.current > len(mi.obVals)-1 {
		return false
	}

	return true
}

// Close closes the existing iterator and resets the state.
func (mi *MemStoreIterator) Close() {
	if mi == nil {
		panic("MemStoreIterator is nil")
	}

	mi.obVals = nil
	mi.current = -1
}
