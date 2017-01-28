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

// Unit tests for testing both MemStore and PersistentStore interfaces.

package storage

import "testing"

// makeLevelDBTestStore creates leveldb |TestStore|.
func makeLevelDBTestStore(t *testing.T) *TestStore {
	leveldbStore, err := NewLevelDBStore("/tmp/shuffler_db")
	if err != nil {
		t.Fatalf("Failed to create a persistent store instance: %v", err)
	}
	return &TestStore{
		store: leveldbStore,
	}
}

func TestEmptyLevelDBStore(t *testing.T) {
	s := makeLevelDBTestStore(t)
	s.doTestEmptyStore(t, false)
	ResetStoreForTesting(s.store, true)
}

func TestAddAndGetObservationsForLevelDBStore(t *testing.T) {
	s := makeLevelDBTestStore(t)
	s.doTestAddAndGetObservations(t)
	ResetStoreForTesting(s.store, true)
}

func TestAddGetAndDeleteObservationsForLevelDBStore(t *testing.T) {
	s := makeLevelDBTestStore(t)
	s.doTestAddGetAndDeleteObservations(t)
	ResetStoreForTesting(s.store, true)
}

func TestShuffleObservationsForLevelDBStore(t *testing.T) {
	s := makeLevelDBTestStore(t)
	s.doTestShuffle(t)
	ResetStoreForTesting(s.store, true)
}

func TestLevelDBInitialization(t *testing.T) {
	s1 := makeLevelDBTestStore(t)

	// populate with sample test data and run some tests
	s1.doTestAddAndGetObservations(t)

	// close existing db handle and clear only in-memory state, but do not destroy
	// the persistent DB state
	ResetStoreForTesting(s1.store, false)

	// check to see if initialization succeeds reading from the existing DB.
	s2 := makeLevelDBTestStore(t)

	// tests if the bucket keys get pre-populated on creation of new store
	// instances by verifying that the store is no longer empty.
	s2.doTestEmptyStore(t, true)
	ResetStoreForTesting(s2.store, true)
}
