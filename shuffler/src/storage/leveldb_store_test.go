// Copyright 2017NewLevelDBStore The Fuchsia Authors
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

// TestPersistentStore tests leveldb implementation.
func TestLevelDBStore(t *testing.T) {
	leveldbStore, err := NewLevelDBStore("/tmp/shuffler_db")
	if err != nil {
		t.Fatalf("Failed to create a persistent store instance: %v", err)
	}
	s := &TestStore{
		store: leveldbStore,
	}

	// reset is invoked here to get rid of any pre-populated state from existing
	// db so that tests are always deterministic.
	destroyOldDb := true
	newDb := true
	reset(t, s.store, newDb, destroyOldDb)
	s.doTestEmptyStore(t, false)

	reset(t, s.store, newDb, destroyOldDb)
	s.doTestAddAndGetObservations(t)

	reset(t, s.store, newDb, destroyOldDb)
	s.doTestAddGetAndDeleteObservations(t)

	reset(t, s.store, newDb, destroyOldDb)
	s.doTestShuffle(t)

	// Close existing db handle and clear only in-memory state, but do not reset
	// the db handle to a new instance here, as it will be recreated below in
	// NewPersistentStore(). Otherwise, resources get locked and
	// NewPersistentStore call fails.
	reset(t, s.store, false, false)
	store2, err := NewLevelDBStore("/tmp/shuffler_db")
	if err != nil {
		t.Fatalf("Failed to create a persistent store instance: %v", err)
	}
	s = &TestStore{
		store: store2,
	}
	// test if the bucket keys get pre-populated on creation of new store
	// instances
	s.doTestEmptyStore(t, true)
}
