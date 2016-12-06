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

package dispatcher

import (
	"crypto/rand"
	"reflect"
	"strconv"
	"strings"
	"testing"
	"time"

	shufflerpb "cobalt"
	"storage"
)

func TestReadyToDispatch(t *testing.T) {
	now := time.Now()

	// Dispatch frequency set to 0, always dispatch!
	if !readyToDispatch(0, &now) {
		t.Errorf("No interval specified, dispatch should always happen!")
	}

	// Dispatch frequency set to 1 hour, dispatch attempt should fail and last
	// timestamp must not be updated.
	if readyToDispatch(1, &now) {
		t.Errorf("Dispatch attempt must fail, as there is one dispatch attempt in the last 1 hour.")
	}

	// Set the dispatch frequency to 1 hour, and validate that readyToDispatch
	// returns true as the elapsed time is greater than 1 hour.
	oneDayAgo := time.Unix(now.Unix()-(60*60*24*1), 0)
	if !readyToDispatch(1, &oneDayAgo) {
		t.Errorf("Dispatch attempt must succeed, as the last dispatch attempt happened more than an hour ago.")
	}

	// Assert that last timestamp has been modified to the current time.
	if uint32(now.Sub(oneDayAgo).Hours()) != 0 {
		t.Errorf("Last dispatch timestamp must be updated to current time.")
	}

	// Dispatch frequency set to 0, always dispatch!
	if !readyToDispatch(0, &now) {
		t.Errorf("No interval specified, multiple dispatch events can happen within the same hour!")
	}
}

// createRandomObservationInfo constructs fake |ObservationInfo| for testing.
func createRandomObservationInfo(pubKey string) *storage.ObservationInfo {
	var bytes = make([]byte, 20)
	rand.Read(bytes)
	return &storage.ObservationInfo{
		CreationTimestamp: time.Now(),
		EncryptedMessage: &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     pubKey,
			Ciphertext: bytes},
	}
}

func TestGetObservationBatchChunk(t *testing.T) {
	key := &shufflerpb.ObservationMetadata{
		CustomerId: uint32(1),
		ProjectId:  uint32(11),
		MetricId:   uint32(111),
		DayIndex:   uint32(2),
	}

	var obInfos []*storage.ObservationInfo
	for i := 0; i < 10; i++ {
		obInfos = append(obInfos, createRandomObservationInfo(strings.Join([]string{"pubkey", strconv.Itoa(i)}, "_")))
	}

	// Retrieve a chunk of size 5 and assert the starting msg and the size of the
	// batch returned.
	chunkSize := 5
	obBatch := getObservationBatchChunk(key, obInfos, 5, 10)
	encMsgList := obBatch.EncryptedObservation
	if len(encMsgList) != chunkSize {
		t.Errorf("Got chunk of size [%v], expected [%d]", len(encMsgList), chunkSize)
	}

	if !reflect.DeepEqual(encMsgList[0], obInfos[5].EncryptedMessage) {
		t.Errorf("Got [%v], expected [%v]", encMsgList[0], obInfos[5].EncryptedMessage)
	}
}

func TestUpdateObservations(t *testing.T) {
	/*
		err := updateObservations(store storage.Store, key shufflerpb.ObservationMetadata, obInfos []*storage.ObservationInfo, disposalAgeInDays uint32)
	*/
}
